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

/* The user can turn each kind on or off. Settings.qml has these numbers, and the
 * settings file has their bits, so add new kinds at the end. */
enum sound_kind { KIND_CHARGER, KIND_LOW, KIND_ANSWER, KIND_SEND, KIND_FAIL,
	KIND_SHUTTER, KIND_SLOTS, KIND_HELLO, KIND_SPARK, KIND_TOUCH, KIND_KEY,
	KIND_SWITCH, KIND_COUNT };
#define SOUND_ALL ((1 << KIND_COUNT) - 1)
/* A sound at each touch is too much for most people. */
#define SOUND_KINDS (SOUND_ALL & ~(1 << KIND_TOUCH | 1 << KIND_KEY | \
    1 << KIND_SWITCH))

/* Start a sound in place of the last one, if the user wants this kind. This does
 * not wait for its end. */
void sound_play(enum sound);
/* Let the user hear a kind, or the volume, without a look at the kinds. */
void sound_show(enum sound_kind);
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
