/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <libavutil/frame.h>

/* One buffer on screen and one for the next frame. */
#define DISPLAY_BUFFERS 2

struct surface {
	uint8_t *pixels;
	uint64_t size;
	uint32_t pitch, handle, fb;
	int width, height;
};

int display_plane(struct surface *, int, int);
void display_unmap(struct surface *);

int64_t now_us(void);
int display_open(const char *, const char *);
int display_offer(const AVFrame *);
int display_close(void);
