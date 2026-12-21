/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <libavutil/frame.h>

int gles_open(const char *, int, int);
int gles_buffer(unsigned, uint32_t *);
int gles_draw(const AVFrame *, unsigned, int, int);
void gles_close(void);
