/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_SOUND_H
#define MOSAICO_SPARK_SOUND_H

#include <stdint.h>

/* The short sounds of the interface. */
enum sound { SOUND_TAP, SOUND_KEY, SOUND_OPEN, SOUND_BACK, SOUND_ON, SOUND_OFF,
	SOUND_HELLO, SOUND_PLUG, SOUND_UNPLUG, SOUND_LOW, SOUND_ATTACH,
	SOUND_FREE, SOUND_SHUTTER, SOUND_SEND, SOUND_ANSWER, SOUND_FAIL,
	SOUND_BOOP, SOUND_DIZZY, SOUND_PEEK, SOUND_HEY, SOUND_COUNT };

/* Start a sound in place of the last one. This does not wait for its end. */
void sound_play(enum sound);
/* Close the speaker at once. The microphone needs the device alone. */
void sound_stop(void);
/* The speaker stays open for the next sound. The first function gives the
 * milliseconds until the second one has work, or -1. */
int sound_wait(void);
void sound_work(void);

/* Compute a sound: return the number of its samples, at most SOUND_ROOM. */
#define SOUND_RATE 24000
#define SOUND_ROOM (SOUND_RATE * 9 / 10)
unsigned int sound_make(enum sound, int16_t *);

#endif
