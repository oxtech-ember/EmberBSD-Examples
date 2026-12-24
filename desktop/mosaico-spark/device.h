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
/* Open the microphone for mu-law sound, one channel. Return a descriptor that
 * does not wait, or -1. */
int device_microphone(int rate);
/* Open the speaker for linear 16-bit samples, one channel, or return -1. */
int device_speaker(int rate);
/* Wait until the last sound is over. */
int device_drain(int fd);
/* Remove the sound that the speaker has not played. */
void device_silence(int fd);
/* TLS needs the date. The board has no clock with a battery. */
int device_clock_set(void);
/* Ask a time server and set the clock. This waits at most two seconds. */
int device_set_clock(void);

#endif
