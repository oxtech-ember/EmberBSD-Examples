/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_MOTION_H
#define MOSAICO_SPARK_MOTION_H

#include <stdint.h>

/* What the hand does with the board. */
enum motion { MOTION_NONE, MOTION_PICKED, MOTION_SHAKEN, MOTION_FACE_DOWN,
	MOTION_FACE_UP };

/* Give a sample of the acceleration in mm/s² each MOTION_MS, or slower while
 * nobody looks. X points to the top of the screen, Y to its left, and Z to the
 * user; a board at rest shows 9800 upward. The look goes to the lower side, in
 * pixels, and is 0 again when the board stays in its new position. */
#define MOTION_MS 100
struct look {
	int x, y;
};
enum motion motion_step(const int sample[3], uint64_t now, struct look *);

#endif
