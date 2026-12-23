/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SHOWCASE_CAMERA_H
#define MOSAICO_SHOWCASE_CAMERA_H

#include <poll.h>
#include <stdint.h>

#include "eqml_input.h"

/* The runner in ../qml-qt-tests/device calls these functions. */
int program_start(struct eqml_ui *);
int program_wait(struct pollfd *, uint64_t now);
int program_work(struct eqml_ui *, const struct pollfd *, uint64_t now);
void program_stop(void);

#endif
