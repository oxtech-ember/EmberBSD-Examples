/* SPDX-License-Identifier: MIT */
#include <stdint.h>

/* Let the refresh of the screen follow the video. No-op without support. */
void pace_open(int);
/*
 * Report a frame on screen: 90 kHz timestamp, arrival, refresh, and the time
 * that a frame needs from its arrival until the display can take it. All
 * times except the first are in microseconds of the monotonic clock.
 */
void pace_frame(int64_t, int64_t, int64_t, int64_t);
/* The screen follows the video with a stable phase. */
int pace_locked(void);
