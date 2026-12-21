/* SPDX-License-Identifier: MIT */
#include <stdint.h>
#include <libavutil/frame.h>

int64_t now_us(void);
int display_open(const char *, const char *);
int display_offer(const AVFrame *);
int display_close(void);
