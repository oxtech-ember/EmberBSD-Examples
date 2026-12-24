/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_CAMERA_H
#define MOSAICO_SPARK_CAMERA_H

#include <poll.h>
#include <stdint.h>

#include "eqml_input.h"

enum camera_state { CAMERA_OFF, CAMERA_STARTS, CAMERA_LIVE,
	CAMERA_SHOOTS, CAMERA_HELD, CAMERA_FAILED };

/* The camera is on only between camera_show(1) and camera_show(0). */
int camera_start(struct eqml_ui *);
void camera_show(int);
/* Hold the next picture and write it to a new JPEG file, if path is not NULL.
 * The state is CAMERA_HELD after that, also if there is no room for the file. */
void camera_shoot(const char *path);
void camera_release(void);
enum camera_state camera_state(void);
int camera_wait(struct pollfd *, uint64_t now);
int camera_work(struct eqml_ui *, const struct pollfd *, uint64_t now);
void camera_stop(void);

#endif
