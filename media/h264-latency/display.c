/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 EmberBSD contributors (AI-assisted).
 * Direct output for one connector, one CRTC and one primary plane.
 */
#include <sys/mman.h>

#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <limits.h>
#include <poll.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include <drm_fourcc.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <libavutil/imgutils.h>
#include <libswscale/swscale.h>

#include "display.h"
#include "pace.h"
#ifdef H264_GLES
#include "gles.h"
static uint32_t in_fence;
#endif

static const char *render;
/* The display controller converts and scales the decoded planes. */
static int planar;
static int fd = -1;
static uint32_t crtc, plane, output, mode_id, fb_id;
static drmModeModeInfo mode;
static struct surface buffers[DISPLAY_BUFFERS];
static struct SwsContext *scaler;
static pthread_t thread;
static pthread_cond_t wake = PTHREAD_COND_INITIALIZER;
static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static AVFrame *latest, *dst;
static int64_t arrival;
static int done, failed, ready;

static uint32_t
property(uint32_t object, uint32_t type, const char *name)
{
	drmModeObjectProperties *props;
	uint32_t id = 0;

	props = drmModeObjectGetProperties(fd, object, type);
	if (!props)
		return 0;
	for (uint32_t i = 0; i < props->count_props; i++) {
		drmModePropertyRes *p = drmModeGetProperty(fd, props->props[i]);

		if (!p)
			continue;
		if (!strcmp(p->name, name))
			id = p->prop_id;
		drmModeFreeProperty(p);
		if (id)
			break;
	}
	drmModeFreeObjectProperties(props);
	return id;
}

static int
setup(void)
{
	drmModeRes *res = drmModeGetResources(fd);
	drmModeConnector *conn = NULL;
	drmModePlaneRes *planes = NULL;
	int rc = -1;

	if (!res || res->count_crtcs != 1 || res->count_connectors != 1)
		goto out;
	crtc = res->crtcs[0];
	output = res->connectors[0];
	conn = drmModeGetConnector(fd, output);
	planes = drmModeGetPlaneResources(fd);
	if (!conn || conn->connection != DRM_MODE_CONNECTED ||
	    !conn->count_modes || !planes || planes->count_planes != 1)
		goto out;
	plane = planes->planes[0];
	mode = conn->modes[0];
	fb_id = property(plane, DRM_MODE_OBJECT_PLANE, "FB_ID");
	if (!fb_id || !mode.hdisplay || !mode.vdisplay ||
	    mode.hdisplay > 1920 || mode.vdisplay > 1080 ||
	    (mode.flags & (DRM_MODE_FLAG_INTERLACE | DRM_MODE_FLAG_DBLSCAN)))
		goto out;
	fprintf(stderr, "KMS %ux%u clock %u kHz\n",
	    mode.hdisplay, mode.vdisplay, mode.clock);
	rc = drmModeCreatePropertyBlob(fd, &mode, sizeof(mode), &mode_id);
out:
	if (planes)
		drmModeFreePlaneResources(planes);
	if (conn)
		drmModeFreeConnector(conn);
	if (res)
		drmModeFreeResources(res);
	return rc;
}

/* Dumb buffers are linear storage. The image format belongs to the user. */
static int
map_surface(struct surface *b, uint32_t bytes, uint32_t rows, uint32_t bpp)
{
	uint64_t offset;

	if (drmModeCreateDumbBuffer(fd, (bytes * 8 + bpp - 1) / bpp, rows, bpp, 0,
	    &b->handle, &b->pitch, &b->size) || b->pitch < bytes ||
	    b->pitch > INT_MAX || b->size < (uint64_t)b->pitch * rows ||
	    b->size > SIZE_MAX ||
	    drmModeMapDumbBuffer(fd, b->handle, &offset) || offset > INT64_MAX)
		return -1;
	b->pixels = mmap(NULL, (size_t)b->size, PROT_READ | PROT_WRITE,
	    MAP_SHARED, fd, (off_t)offset);
	if (b->pixels == MAP_FAILED) {
		b->pixels = NULL;
		return -1;
	}
	return 0;
}

void
display_unmap(struct surface *b)
{
	if (b->pixels)
		munmap(b->pixels, (size_t)b->size);
	if (b->handle)
		drmModeDestroyDumbBuffer(fd, b->handle);
	*b = (struct surface){0};
}

static int
framebuffer(struct surface *b)
{
	uint32_t handles[4] = {b->handle}, pitches[4] = {b->pitch};
	uint32_t offsets[4] = {0};

	return drmModeAddFB2(fd, mode.hdisplay, mode.vdisplay,
	    DRM_FORMAT_XRGB8888, handles, pitches, offsets, &b->fb, 0);
}

/* Copy the decoded planes. Return 1 if the plane needs a new geometry. */
static int
copy_planes(const AVFrame *f, struct surface *b)
{
	static int width, height;
	static enum AVColorSpace colorspace;
	uint32_t w = (uint32_t)f->width, h = (uint32_t)f->height;
	uint32_t chroma = b->pitch / 2;
	uint32_t handles[4] = {b->handle, b->handle, b->handle};
	uint32_t pitches[4] = {b->pitch, chroma, chroma};
	uint32_t offsets[4] = {0, b->pitch * h, b->pitch * h + chroma * h / 2};
	uint8_t *data[4] = {b->pixels, b->pixels + offsets[1],
	    b->pixels + offsets[2]};
	int strides[4] = {(int)b->pitch, (int)chroma, (int)chroma};
	int changed = width != f->width || height != f->height ||
	    colorspace != f->colorspace;

	if (f->format != AV_PIX_FMT_YUV420P || f->color_range == AVCOL_RANGE_JPEG ||
	    ((w | h) & 1) || w > b->pitch || b->size < (uint64_t)b->pitch * h * 3 / 2)
		return -1;
	if (b->width != f->width || b->height != f->height) {
		if (b->fb)
			drmModeRmFB(fd, b->fb);
		b->fb = 0;
		if (drmModeAddFB2(fd, w, h, DRM_FORMAT_YUV420, handles, pitches,
		    offsets, &b->fb, 0))
			return -1;
		b->width = f->width;
		b->height = f->height;
	}
	av_image_copy(data, strides, (const uint8_t *const *)f->data, f->linesize,
	    AV_PIX_FMT_YUV420P, f->width, f->height);
	width = f->width;
	height = f->height;
	colorspace = f->colorspace;
	return changed;
}

#ifdef H264_GLES
int
display_plane(struct surface *b, int w, int h)
{
	int dma;

	display_unmap(b);
	if (map_surface(b, (uint32_t)w, (uint32_t)h, 32) ||
	    drmPrimeHandleToFD(fd, b->handle, DRM_CLOEXEC | DRM_RDWR, &dma))
		return -1;
	return dma;
}

static int
import_buffer(unsigned i)
{
	struct surface *b = &buffers[i];
	int dma = gles_buffer(i, &b->pitch);
	int rc;

	if (dma < 0)
		return -1;
	rc = drmPrimeFDToHandle(fd, dma, &b->handle);
	close(dma);
	return rc ? -1 : framebuffer(b);
}
#endif

static int
modeset(drmModeAtomicReq *req)
{
	return drmModeAtomicAddProperty(req, crtc,
	    property(crtc, DRM_MODE_OBJECT_CRTC, "MODE_ID"), mode_id) < 0 ||
	    drmModeAtomicAddProperty(req, crtc,
	    property(crtc, DRM_MODE_OBJECT_CRTC, "ACTIVE"), 1) < 0 ||
	    drmModeAtomicAddProperty(req, output,
	    property(output, DRM_MODE_OBJECT_CONNECTOR, "CRTC_ID"), crtc) < 0 ||
	    drmModeAtomicAddProperty(req, plane,
	    property(plane, DRM_MODE_OBJECT_PLANE, "CRTC_ID"), crtc) < 0 ? -1 : 0;
}

/* Place a source picture of sw x sh in a centered rectangle of w x h. */
static int
geometry(drmModeAtomicReq *req, int sw, int sh, int w, int h)
{
	static const char *names[] = {"SRC_X", "SRC_Y", "SRC_W", "SRC_H",
	    "CRTC_X", "CRTC_Y", "CRTC_W", "CRTC_H"};
	uint64_t v[] = {0, 0, (uint64_t)sw << 16, (uint64_t)sh << 16,
	    (uint64_t)(mode.hdisplay - w) / 2, (uint64_t)(mode.vdisplay - h) / 2,
	    (uint64_t)w, (uint64_t)h};

	for (unsigned i = 0; i < sizeof(v) / sizeof(v[0]); i++)
		if (drmModeAtomicAddProperty(req, plane,
		    property(plane, DRM_MODE_OBJECT_PLANE, names[i]), v[i]) < 0)
			return -1;
	return 0;
}

/* The property values are the DRM_COLOR_YCBCR numbers of the kernel. */
static int
encoding(drmModeAtomicReq *req, const AVFrame *f)
{
	return drmModeAtomicAddProperty(req, plane,
	    property(plane, DRM_MODE_OBJECT_PLANE, "COLOR_ENCODING"),
	    f->colorspace == AVCOL_SPC_BT709) < 0 ? -1 : 0;
}

static int
scale(const AVFrame *f, struct surface *b, int w, int h)
{
	uint8_t *data[4] = {b->pixels};
	int strides[4] = {(int)b->pitch};

	if (b->width != w || b->height != h) {
		memset(b->pixels, 0, (size_t)b->size);
		b->width = w;
		b->height = h;
	}
	data[0] += (size_t)((mode.vdisplay - h) / 2) * b->pitch +
	    (size_t)((mode.hdisplay - w) / 2) * 4;

	if (dst) {
		dst->width = w;
		dst->height = h;
		dst->format = AV_PIX_FMT_BGR0;
		dst->data[0] = data[0];
		dst->linesize[0] = strides[0];
		if (sws_scale_frame(scaler, dst, f) < 0)
			return -1;
	} else {
		scaler = sws_getCachedContext(scaler, f->width, f->height, f->format,
		    w, h, AV_PIX_FMT_BGR0, SWS_FAST_BILINEAR,
		    NULL, NULL, NULL);
		if (!scaler || sws_scale(scaler, (const uint8_t *const *)f->data,
		    f->linesize, 0, f->height, data, strides) != h)
			return -1;
	}
	return 0;
}

/* The frames of prepare() carry no timestamp and stay out of the report. */
static void
event_row(const char *name, int64_t pts, int64_t stamp)
{
	if (pts != AV_NOPTS_VALUE)
		printf("%s,%" PRId64 ",%" PRId64 ",0\n", name, pts, stamp);
}

static int
finish_flip(const struct surface *b, int64_t pts, int64_t *shown)
{
	struct drm_event_vblank event;
	struct pollfd pfd = {.fd = fd, .events = POLLIN};
	int64_t stamp;

	if (poll(&pfd, 1, 2000) != 1 || pfd.revents != POLLIN ||
	    read(fd, &event, sizeof(event)) != (ssize_t)sizeof(event) ||
	    event.base.type != DRM_EVENT_FLIP_COMPLETE ||
	    event.base.length != sizeof(event) || event.user_data != (uintptr_t)b ||
	    event.crtc_id != crtc || event.tv_usec >= 1000000)
		return -1;
	stamp = (int64_t)event.tv_sec * 1000000 + event.tv_usec;
	event_row("flip", pts, stamp);
	*shown = stamp;
	return 0;
}

static int
show(const AVFrame *f, unsigned index, int first, int64_t since)
{
	struct surface *b = &buffers[index];
	uint32_t flags = DRM_MODE_ATOMIC_NONBLOCK | DRM_MODE_PAGE_FLIP_EVENT;
	drmModeAtomicReq *req = NULL;
	int rc = -1, fence = -1, moved = first;
	int64_t deadline, ready_at, shown, begin = now_us();
	int w = mode.hdisplay, h = mode.vdisplay;

	/* Fit the square-pixel test picture without stretching it. */
	if ((int64_t)w * f->height > (int64_t)h * f->width)
		w = (int)((int64_t)h * f->width / f->height);
	else
		h = (int)((int64_t)w * f->height / f->width);
	if (!w || !h)
		return -1;
#ifdef H264_GLES
	if (render) {
		if (first) {
			in_fence = property(plane, DRM_MODE_OBJECT_PLANE,
			    "IN_FENCE_FD");
			if (!in_fence || gles_open(render, mode.hdisplay,
			    mode.vdisplay))
				return -1;
			for (unsigned i = 0; i < DISPLAY_BUFFERS; i++)
				if (import_buffer(i))
					return -1;
		}
		fence = gles_draw(f, index, w, h);
		if (fence < 0)
			return -1;
	} else
#endif
	if (planar) {
		moved = copy_planes(f, b);
		if (moved < 0)
			return -1;
	} else if (scale(f, b, w, h))
		return -1;
	event_row("convert", f->pts, begin);
	ready_at = now_us();
	event_row("submit", f->pts, ready_at);
	req = drmModeAtomicAlloc();
	if (!req)
		goto out;
#ifdef H264_GLES
	if (fence >= 0 && drmModeAtomicAddProperty(req, plane,
	    in_fence, (uint64_t)fence) < 0)
		goto out;
#endif
	if (first) {
		flags |= DRM_MODE_ATOMIC_ALLOW_MODESET;
		if (modeset(req))
			goto out;
	}
	if (moved && (planar ? geometry(req, f->width, f->height, w, h) ||
	    encoding(req, f) :
	    geometry(req, mode.hdisplay, mode.vdisplay, mode.hdisplay,
	    mode.vdisplay)))
		goto out;
	if (drmModeAtomicAddProperty(req, plane, fb_id, b->fb) < 0)
		goto out;
	/* A flip can precede completion of the previous commit's cleanup. */
	deadline = now_us() + 100000;
	while (drmModeAtomicCommit(fd, req, flags, b)) {
		if (errno != EBUSY || now_us() >= deadline || poll(NULL, 0, 1))
			goto out;
	}
	/* A second queued frame would add one refresh period of delay. */
	rc = finish_flip(b, f->pts, &shown);
	/* The display engine needs about 2 ms before a refresh, the GPU pass 3. */
	if (!rc && since)
		pace_frame(f->pts, since, shown,
		    ready_at - begin + (render ? 5000 : 2000));
out:
	if (fence >= 0)
		close(fence);
	if (req)
		drmModeAtomicFree(req);
	return rc;
}

/* Set the mode and build both shaders before the first network frame. */
static int
prepare(void)
{
	AVFrame *f = av_frame_alloc();
	int rc = -1;

	if (!f)
		return -1;
	f->width = f->height = 64;
	f->format = AV_PIX_FMT_YUV420P;
	f->pts = AV_NOPTS_VALUE;
	if (av_frame_get_buffer(f, 0) == 0) {
		for (int i = 0; i < 3; i++)
			memset(f->data[i], i ? 128 : 16,
			    (size_t)f->linesize[i] * (i ? 32 : 64));
		f->colorspace = AVCOL_SPC_SMPTE170M;
		rc = show(f, 0, 1, 0);
		f->colorspace = AVCOL_SPC_BT709;
		if (!rc)
			rc = show(f, 1, 0, 0);
	}
	av_frame_free(&f);
	return rc;
}

/*
 * After one missed refresh, each frame waits for the flip of the previous
 * frame. This adds up to one refresh period until the phase changes. Drop a
 * frame that waited for long, so that the next frame finds a free display.
 * If the screen follows the video, the phase does not change by itself.
 */

static int
late(int64_t since)
{
	static int64_t dropped;
	int64_t now = now_us();

	if (pace_locked() ? now - since < 1500 || now - dropped < 100000 :
	    now - since < 5000 || now - dropped < 500000)
		return 0;
	dropped = now;
	return 1;
}

/* The decoder can replace the one frame that waits for the worker. */
static void *
worker(void *unused)
{
	AVFrame *f;
	int64_t since;
	unsigned index = 0;
	int rc = prepare();

	(void)unused;
	pthread_mutex_lock(&lock);
	ready = 1;
	failed = rc != 0;
	pthread_cond_broadcast(&wake);
	pthread_mutex_unlock(&lock);
	while (!rc) {
		pthread_mutex_lock(&lock);
		while (!latest && !done)
			pthread_cond_wait(&wake, &lock);
		f = latest;
		latest = NULL;
		since = arrival;
		pthread_mutex_unlock(&lock);
		if (!f)
			break;
		if (late(since)) {
			av_frame_free(&f);
			continue;
		}
		rc = show(f, index, 0, since);
		av_frame_free(&f);
		index = (index + 1) % DISPLAY_BUFFERS;
	}
	if (rc) {
		fprintf(stderr, "KMS display failed (errno %d)\n", errno);
		pthread_mutex_lock(&lock);
		failed = 1;
		pthread_mutex_unlock(&lock);
	}
#ifdef H264_GLES
	if (render)
		gles_close();
#endif
	return NULL;
}

int
display_offer(const AVFrame *f)
{
	AVFrame *copy;
	int rc;

	if (fd == -1)
		return 0;
	copy = av_frame_clone(f);
	if (!copy)
		return AVERROR(ENOMEM);
	pthread_mutex_lock(&lock);
	av_frame_free(&latest);
	latest = copy;
	arrival = now_us();
	rc = failed ? AVERROR(EIO) : 0;
	pthread_cond_signal(&wake);
	pthread_mutex_unlock(&lock);
	return rc;
}

static void
release(void)
{
	for (int i = 0; i < DISPLAY_BUFFERS; i++)
		if (buffers[i].pixels)
			display_unmap(&buffers[i]);
	/* Closing the file releases the KMS objects. Leave active scanout intact. */
	close(fd);
	fd = -1;
}

int
display_open(const char *path, const char *method)
{
	uint64_t monotonic;
	int rc;

	if (method && strcmp(method, "plane") == 0) {
		planar = 1;
	} else if (method && strcmp(method, "threads") == 0) {
		dst = av_frame_alloc();
		scaler = sws_alloc_context();
		if (!dst || !scaler)
			return -1;
		scaler->flags = SWS_FAST_BILINEAR;
		scaler->threads = 2;
	} else if (method) {
#ifdef H264_GLES
		render = method;
#else
		errno = EINVAL;
		return -1;
#endif
	}
	fd = open(path, O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return -1;
	if (drmSetClientCap(fd, DRM_CLIENT_CAP_ATOMIC, 1) ||
	    drmGetCap(fd, DRM_CAP_TIMESTAMP_MONOTONIC, &monotonic) || !monotonic ||
	    setup())
		goto fail;
	if (!render) {
		for (int i = 0; i < DISPLAY_BUFFERS; i++)
			if (planar ? map_surface(&buffers[i], 1920, 1088 * 3 / 2, 8) :
			    map_surface(&buffers[i], 4U * mode.hdisplay,
			    mode.vdisplay, 32) || framebuffer(&buffers[i]))
				goto fail;
	}
	pace_open(fd);
	if (pthread_create(&thread, NULL, worker, NULL))
		goto fail;
	pthread_mutex_lock(&lock);
	while (!ready)
		pthread_cond_wait(&wake, &lock);
	rc = failed;
	pthread_mutex_unlock(&lock);
	return rc ? display_close() : 0;
fail:
	release();
	return -1;
}

int
display_close(void)
{
	if (fd != -1) {
		pthread_mutex_lock(&lock);
		done = 1;
		pthread_cond_signal(&wake);
		pthread_mutex_unlock(&lock);
		pthread_join(thread, NULL);
		av_frame_free(&latest);
		release();
	}
	av_frame_free(&dst);
	sws_free_context(&scaler);
	return failed ? -1 : 0;
}
