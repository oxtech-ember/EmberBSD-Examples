/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_H
#define MOSAICO_SPARK_H

#include <poll.h>
#include <stdint.h>

#include "eqml_input.h"

/* The runner in ../qml-qt-tests/device calls these functions. */
int program_start(struct eqml_ui *);
int program_wait(struct pollfd *, uint64_t now);
int program_work(struct eqml_ui *, const struct pollfd *, uint64_t now);
void program_stop(void);
/* The runner gives each touch here first. Return 1 to keep it, or 2 to keep it
 * only out of the log. */
#define PROGRAM_POINTER
int program_pointer(enum eqml_phase, int32_t x, int32_t y, uint64_t now);

/* The files that program_wait() gives. */
#define PROGRAM_FILES 2

/* Other jobs of this file: a second static program needs more flash memory.
 * Return -1 if the arguments are for the runner. */
#define PROGRAM_COMMAND
int program_command(int argc, char **argv);

#endif
