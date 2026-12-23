/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * The camera page of the showcase. The camera operates only while its page is
 * on the screen. It starts and stops after the pages came to rest, because the
 * calls to the driver take longer than one frame of the movement.
 */

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/videoio.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "camera.h"
#include "camera-picture.h"
#include "mosaico-showcase.h"

#define DEVICE "/dev/video0"
#define BUFFERS 2
#define REST_MS 520 /* the pages move for 460 ms */
#define SILENCE_MS 3000 /* a camera without pictures for this time failed */
#define CORNER 18

struct buffer {
	void *data;
	size_t length;
};

static uint16_t pixels[PICTURE_WIDTH * PICTURE_HEIGHT];
static const struct eqml_bitmap picture = {
	.width = PICTURE_WIDTH, .height = PICTURE_HEIGHT, .pixels = pixels,
	.pixel_count = PICTURE_WIDTH * PICTURE_HEIGHT
};

static struct {
	struct eqml_ui *ui;
	int fd;
	int shown, failed, still;
	int moved; /* the page changed since the last work */
	uint64_t since, last_frame;
	struct buffer buffers[BUFFERS];
} camera = { .fd = -1 };

static void
on_signal(void *cookie, const char *name)
{
	(void)cookie;
	if (strcmp(name, "cameraTouched") == 0) {
		if (eqml_ui_visible(camera.ui,
		    eqml_showcase_node_cameraPicture))
			camera.still = !camera.still;
		return;
	}
	/* After a failure, another press on the icon tries again. */
	if (camera.shown == (strcmp(name, "cameraShown") == 0) &&
	    !(camera.shown && camera.failed))
		return;
	camera.shown = strcmp(name, "cameraShown") == 0;
	camera.moved = 1;
	/* Until the next start, the page says that the camera starts. */
	(void)eqml_ui_set_visible(camera.ui,
	    eqml_showcase_node_cameraPicture, 0);
	if (camera.shown) {
		camera.failed = camera.still = 0;
		(void)eqml_ui_set_visible(camera.ui,
		    eqml_showcase_node_cameraNone, 0);
		(void)eqml_ui_set_visible(camera.ui,
		    eqml_showcase_node_cameraWait, 1);
	}
}

static void
camera_close(void)
{
	enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	size_t i;

	if (camera.fd == -1)
		return;
	(void)ioctl(camera.fd, VIDIOC_STREAMOFF, &type);
	for (i = 0; i < BUFFERS; i++) {
		if (camera.buffers[i].data != NULL)
			(void)munmap(camera.buffers[i].data,
			    camera.buffers[i].length);
		camera.buffers[i].data = NULL;
	}
	(void)close(camera.fd);
	camera.fd = -1;
}

static int
camera_open(void)
{
	enum v4l2_buf_type type = V4L2_BUF_TYPE_VIDEO_CAPTURE;
	struct v4l2_format format = { .type = type };
	struct v4l2_requestbuffers request = { .type = type,
	    .count = BUFFERS, .memory = V4L2_MEMORY_MMAP };
	const struct v4l2_pix_format *pix = &format.fmt.pix;
	uint32_t i;
	int error;

	camera.fd = open(DEVICE, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
	if (camera.fd == -1)
		return -1;
	if (ioctl(camera.fd, VIDIOC_G_FMT, &format) == -1)
		goto fail;
	if (pix->width != CAMERA_WIDTH || pix->height != CAMERA_HEIGHT ||
	    pix->pixelformat != V4L2_PIX_FMT_UYVY ||
	    (pix->bytesperline != 0 && pix->bytesperline != CAMERA_WIDTH * 2) ||
	    pix->sizeimage != CAMERA_BYTES) {
		errno = ENOTSUP;
		goto fail;
	}
	if (ioctl(camera.fd, VIDIOC_REQBUFS, &request) == -1)
		goto fail;
	if (request.count != BUFFERS) {
		errno = ENOBUFS;
		goto fail;
	}
	for (i = 0; i < BUFFERS; i++) {
		struct v4l2_buffer b = { .type = type,
		    .memory = V4L2_MEMORY_MMAP, .index = i };
		void *data;

		if (ioctl(camera.fd, VIDIOC_QUERYBUF, &b) == -1)
			goto fail;
		if (b.length < CAMERA_BYTES) {
			errno = EIO;
			goto fail;
		}
		data = mmap(NULL, b.length, PROT_READ, MAP_SHARED, camera.fd,
		    (off_t)b.m.offset);
		if (data == MAP_FAILED)
			goto fail;
		camera.buffers[i] = (struct buffer){ data, b.length };
		if (ioctl(camera.fd, VIDIOC_QBUF, &b) == -1)
			goto fail;
	}
	if (ioctl(camera.fd, VIDIOC_STREAMON, &type) == -1)
		goto fail;
	return 0;
fail:
	error = errno;
	camera_close();
	errno = error;
	return -1;
}

/* Put the background of the scene on the corners outside of the arcs. */
static void
round_corners(void)
{
	const struct eqml_node *background =
	    &eqml_showcase.program->nodes[eqml_showcase_node_background];
	const struct eqml_node *place =
	    &eqml_showcase.program->nodes[eqml_showcase_node_cameraPicture];
	unsigned int x, y, corner;

	for (y = 0; y < CORNER; y++) {
		for (x = 0; x < CORNER; x++) {
			const unsigned int dx = 2 * (CORNER - x) - 1;
			const unsigned int dy = 2 * (CORNER - y) - 1;

			if (dx * dx + dy * dy <= 4 * CORNER * CORNER)
				continue;
			for (corner = 0; corner < 4; corner++) {
				const unsigned int px = corner & 1 ?
				    PICTURE_WIDTH - 1 - x : x;
				const unsigned int py = corner & 2 ?
				    PICTURE_HEIGHT - 1 - y : y;

				pixels[py * PICTURE_WIDTH + px] =
				    background->bitmap->pixels[
				    ((unsigned int)place->y + py) *
				    background->width +
				    (unsigned int)place->x + px];
			}
		}
	}
}

/* Take all complete frames and draw the newest. */
static int
camera_read(uint64_t now)
{
	struct v4l2_buffer newest, b;
	int count = 0;

	for (;;) {
		b = (struct v4l2_buffer){ .type = V4L2_BUF_TYPE_VIDEO_CAPTURE,
		    .memory = V4L2_MEMORY_MMAP };
		if (ioctl(camera.fd, VIDIOC_DQBUF, &b) == -1) {
			if (errno == EAGAIN || errno == EINTR)
				break;
			return -1;
		}
		if (b.index >= BUFFERS) {
			errno = EIO;
			return -1;
		}
		if (count++ != 0 &&
		    ioctl(camera.fd, VIDIOC_QBUF, &newest) == -1)
			return -1;
		newest = b;
	}
	if (count == 0)
		return 0;
	count = 0;
	if (newest.bytesused == CAMERA_BYTES &&
	    (newest.flags & V4L2_BUF_FLAG_ERROR) == 0) {
		camera.last_frame = now;
		/* The picture does not move with the pages. */
		if (!camera.still && now >= camera.since + REST_MS) {
			camera_picture(camera.buffers[newest.index].data, pixels);
			round_corners();
			count = 1;
		}
	}
	return ioctl(camera.fd, VIDIOC_QBUF, &newest) == -1 ? -1 : count;
}

/* Say on the page that there is no camera. The program continues. */
static int
camera_failed(struct eqml_ui *ui, const char *what)
{
	perror(what);
	camera_close();
	camera.failed = 1;
	if (eqml_ui_set_visible(ui, eqml_showcase_node_cameraPicture, 0) == -1 ||
	    eqml_ui_set_visible(ui, eqml_showcase_node_cameraWait, 0) == -1 ||
	    eqml_ui_set_visible(ui, eqml_showcase_node_cameraNone, 1) == -1)
		return -1;
	return 1;
}

int
program_start(struct eqml_ui *ui)
{
	camera.ui = ui;
	eqml_ui_set_signal_handler(ui, on_signal, NULL);
	return eqml_ui_set_bitmap(ui, eqml_showcase_node_cameraPicture,
	    &picture);
}

int
program_wait(struct pollfd *pfd, uint64_t now)
{
	if (camera.shown == (camera.fd != -1) || camera.failed) {
		pfd->fd = camera.fd;
		return camera.fd == -1 ? -1 : SILENCE_MS;
	}
	/* The driver waits until the pages are at rest. */
	if (camera.moved || now >= camera.since + REST_MS)
		return 0;
	return (int)(camera.since + REST_MS - now);
}

int
program_work(struct eqml_ui *ui, const struct pollfd *pfd, uint64_t now)
{
	int count;

	if (camera.moved) {
		camera.moved = 0;
		camera.since = now;
	}
	if (camera.shown != (camera.fd != -1) && !camera.failed) {
		if (now < camera.since + REST_MS)
			return 0;
		if (!camera.shown) {
			camera_close();
			return 0;
		}
		if (camera_open() == -1)
			return camera_failed(ui, "open the camera");
		camera.last_frame = now;
		return 0;
	}
	if (camera.fd == -1 || !camera.shown)
		return 0;
	count = 0;
	if (pfd->fd == camera.fd && pfd->revents != 0) {
		count = camera_read(now);
		if (count == -1)
			return camera_failed(ui, "read the camera");
	}
	if (now > camera.last_frame + SILENCE_MS) {
		errno = ETIMEDOUT;
		return camera_failed(ui, "wait for the camera");
	}
	if (count == 0)
		return 0;
	/* The same bitmap again marks its area as changed. */
	if (eqml_ui_set_bitmap(ui, eqml_showcase_node_cameraPicture,
	    &picture) == -1 ||
	    eqml_ui_set_visible(ui, eqml_showcase_node_cameraPicture, 1) == -1)
		return -1;
	return 1;
}

void
program_stop(void)
{
	camera_close();
}
