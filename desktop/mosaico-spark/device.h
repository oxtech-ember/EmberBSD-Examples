/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_DEVICE_H
#define MOSAICO_SPARK_DEVICE_H

#include <stddef.h>

/* Percent. Return -1 if the hardware has no such control. */
int device_brightness(int percent);
int device_volume(int percent);
/* Volts of the battery in hundredths, or -1. */
int device_battery(void);
void device_version(char *, size_t);
void device_uptime(char *, size_t);
void device_restart(void);

#endif
