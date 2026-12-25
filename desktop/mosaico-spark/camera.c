/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * The live picture of the camera module in a circle. The camera operates only
 * while its page is on the screen. It starts after the page came to rest,
 * because the calls to the driver take longer than one frame of the movement.
 */

#include <sys/types.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/videoio.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "camera.h"
#include "camera-picture.h"
#include "jpeg.h"
#include "mosaico-spark.h"

#define DEVICE "/dev/video0"
#define BUFFERS 2
#define REST_MS 360 /* the page moves for 320 ms */
#define SILENCE_MS 3000 /* a camera without pictures for this time failed */
#define RADIUS (PICTURE_WIDTH / 2)
#define LINE 3 /* the ring around the picture */
#define RING_COLOR 0xfcac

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
	enum camera_state state;
	int fd;
	int moved; /* the page changed since the last work */
	const char *photo; /* the file for the next picture, or NULL */
	char *jpeg; /* the held picture, or NULL */
	size_t jpeg_size;
	uint64_t since, last_frame;
	struct buffer buffers[BUFFERS];
	/* The first pixel in each row that is in the ring, and in the picture. */
	uint8_t outer[PICTURE_HEIGHT], inner[PICTURE_HEIGHT];
} camera = { .fd = -1 };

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

/* Return the first of the left pixels of a row that is within the radius. */
static uint8_t
first_inside(unsigned int y, unsigned int radius)
{
	const int dy = 2 * (int)y + 1 - 2 * RADIUS;
	unsigned int x;

	for (x = 0; x < RADIUS; x++) {
		const int dx = 2 * (int)x + 1 - 2 * RADIUS;

		if ((unsigned int)(dx * dx + dy * dy) <= 4 * radius * radius)
			break;
	}
	return (uint8_t)x;
}

/* Put the background around the circle, and the ring on its edge. */
static void
round_picture(void)
{
	unsigned int x, y;

	for (y = 0; y < PICTURE_HEIGHT; y++) {
		uint16_t *row = pixels + y * PICTURE_WIDTH;

		for (x = 0; x < camera.inner[y]; x++)
			row[x] = row[PICTURE_WIDTH - 1 - x] =
			    x < camera.outer[y] ? eqml_spark.background :
			    RING_COLOR;
	}
}

static void
drop_photo(void)
{
	free(camera.jpeg);
	camera.jpeg = NULL;
	camera.photo = NULL;
}

/* The buffers of the camera use most of the memory. Keep the picture here
 * until they are free: there can be no room for a file before that. */
static void
hold_photo(const void *frame)
{
	FILE *f = open_memstream(&camera.jpeg, &camera.jpeg_size);
	int error;

	if (f == NULL) {
		camera.jpeg = NULL;
		return;
	}
	error = jpeg_write(f, frame);
	if (fclose(f) != 0 || error != 0) {
		free(camera.jpeg);
		camera.jpeg = NULL;
	}
}

/* The file must be complete or not there. */
static void
save_photo(void)
{
	const int fd = open(camera.photo, O_WRONLY | O_CREAT | O_EXCL |
	    O_CLOEXEC, 0600);

	if (fd == -1)
		return;
	if (write(fd, camera.jpeg, camera.jpeg_size) !=
	    (ssize_t)camera.jpeg_size)
		(void)unlink(camera.photo);
	(void)close(fd);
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
		if (camera.state != CAMERA_HELD) {
			camera_picture(camera.buffers[newest.index].data, pixels);
			round_picture();
			count = 1;
			/* The user sees and sends the same picture. */
			if (camera.state == CAMERA_SHOOTS) {
				if (camera.photo != NULL)
					hold_photo(camera.buffers[newest.index]
					    .data);
				camera.state = CAMERA_HELD;
			}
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
	camera.state = CAMERA_FAILED;
	if (eqml_ui_set_visible(ui, eqml_spark_node_cameraPicture, 0) == -1 ||
	    eqml_ui_set_visible(ui, eqml_spark_node_cameraWait, 0) == -1 ||
	    eqml_ui_set_visible(ui, eqml_spark_node_cameraNone, 1) == -1)
		return -1;
	return 1;
}

int
camera_start(struct eqml_ui *ui)
{
	unsigned int y;

	camera.ui = ui;
	for (y = 0; y < PICTURE_HEIGHT; y++) {
		camera.outer[y] = first_inside(y, RADIUS);
		camera.inner[y] = first_inside(y, RADIUS - LINE);
	}
	return eqml_ui_set_bitmap(ui, eqml_spark_node_cameraPicture, &picture);
}

void
camera_show(int on)
{
	camera.state = on ? CAMERA_STARTS : CAMERA_OFF;
	drop_photo();
	camera.moved = 1;
	(void)eqml_ui_set_visible(camera.ui, eqml_spark_node_cameraPicture, 0);
	(void)eqml_ui_set_visible(camera.ui, eqml_spark_node_cameraNone, 0);
	(void)eqml_ui_set_visible(camera.ui, eqml_spark_node_cameraWait, 1);
}

void
camera_shoot(const char *path)
{
	if (camera.state != CAMERA_LIVE)
		return;
	drop_photo();
	camera.photo = path;
	camera.state = CAMERA_SHOOTS;
}

void
camera_release(void)
{
	if (camera.state == CAMERA_SHOOTS || camera.state == CAMERA_HELD)
		camera.state = CAMERA_LIVE;
	drop_photo();
}

void
camera_finish(void)
{
	camera_close();
	if (camera.photo != NULL && camera.jpeg != NULL)
		save_photo();
	camera_show(0);
}

enum camera_state
camera_state(void)
{
	return camera.state;
}

/* Return nonzero while the driver must open or close the camera. */
static int
must_switch(void)
{
	return camera.state != CAMERA_FAILED &&
	    (camera.state != CAMERA_OFF) != (camera.fd != -1);
}

int
camera_wait(struct pollfd *pfd, uint64_t now)
{
	if (!must_switch()) {
		pfd->fd = camera.fd;
		return camera.fd == -1 ? -1 : SILENCE_MS;
	}
	if (camera.moved || now >= camera.since + REST_MS)
		return 0;
	return (int)(camera.since + REST_MS - now);
}

int
camera_work(struct eqml_ui *ui, const struct pollfd *pfd, uint64_t now)
{
	int count = 0;

	if (camera.moved) {
		camera.moved = 0;
		camera.since = now;
	}
	if (must_switch()) {
		if (now < camera.since + REST_MS)
			return 0;
		if (camera.state == CAMERA_OFF) {
			camera_close();
			return 0;
		}
		if (camera_open() == -1)
			return camera_failed(ui, "open the camera");
		camera.last_frame = now;
		return 0;
	}
	if (camera.fd == -1 || camera.state == CAMERA_OFF)
		return 0;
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
	if (camera.state == CAMERA_STARTS)
		camera.state = CAMERA_LIVE;
	/* The same bitmap again marks its area as changed. */
	if (eqml_ui_set_bitmap(ui, eqml_spark_node_cameraPicture,
	    &picture) == -1 ||
	    eqml_ui_set_visible(ui, eqml_spark_node_cameraPicture, 1) == -1)
		return -1;
	return 1;
}

void
camera_stop(void)
{
	camera_close();
}
