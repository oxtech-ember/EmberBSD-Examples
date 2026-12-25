/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_STATUS_H
#define MOSAICO_SPARK_STATUS_H

#include <stdint.h>

#include "eqml_input.h"

/* The time, the battery and the traffic of the network, for the pages with the ring.
 * status_work() returns 1 for a new picture and -1 after an error. */
int status_wait(uint64_t now);
int status_work(struct eqml_ui *, uint64_t now);

#endif
