/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_STATUS_H
#define MOSAICO_SPARK_STATUS_H

#include <stdint.h>

#include "eqml_input.h"
#include "slots.h"

/* The time, the battery and the traffic of the network, for the pages with the
 * ring. status_work() returns 1 after a change and -1 after an error. */
int status_wait(uint64_t now);
/* The page of the clock has a larger clock and no traffic. */
void status_rest(int resting);
/* Report whether the screen can show the clock: 1 with USB power, or with more
 * than 20 % in the battery if the user permits it. */
int status_may_rest(void);
/* Show in the tab of a slot what is there, or a plus for PORT_NONE. Return -1
 * after an error. */
int status_slot(struct eqml_ui *, enum side, int port, int live);
int status_work(struct eqml_ui *, uint64_t now);

#endif
