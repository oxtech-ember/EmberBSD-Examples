/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * The sounds of the interface are notes, not files: a few bytes for each one.
 * They have one family of soft bells. Up is on, open or good, and down is the
 * opposite.
 */

#include <sys/types.h>

#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "device.h"
#include "settings.h"
#include "sound.h"

#define KEEP_MS 1500		/* the speaker needs time to open */

enum voice { SOFT, BELL, NOISE };

struct note {
	uint16_t at, ms;	/* milliseconds */
	uint16_t from, to;	/* Hz */
	uint8_t level;		/* percent */
	uint8_t voice;
};

#define NOTES 4
static const struct note sounds[SOUND_COUNT][NOTES] = {
	[SOUND_TAP] = { { 0, 34, 1320, 990, 30, SOFT } },
	[SOUND_KEY] = { { 0, 22, 1760, 1480, 20, SOFT } },
	[SOUND_OPEN] = { { 0, 70, 587, 659, 28, SOFT },
	    { 55, 150, 880, 880, 30, BELL } },
	[SOUND_BACK] = { { 0, 70, 880, 784, 28, SOFT },
	    { 55, 140, 587, 587, 30, BELL } },
	[SOUND_ON] = { { 0, 45, 784, 784, 28, SOFT },
	    { 50, 130, 1175, 1175, 34, BELL } },
	[SOUND_OFF] = { { 0, 45, 1175, 1175, 24, SOFT },
	    { 50, 120, 698, 698, 32, BELL } },
	[SOUND_HELLO] = { { 0, 380, 523, 523, 30, BELL },
	    { 110, 380, 659, 659, 32, BELL }, { 220, 400, 784, 784, 34, BELL },
	    { 340, 540, 1047, 1047, 40, BELL } },
	[SOUND_PLUG] = { { 0, 260, 523, 523, 36, BELL },
	    { 95, 300, 784, 784, 40, BELL },
	    { 200, 620, 1047, 1047, 46, BELL } },
	[SOUND_UNPLUG] = { { 0, 220, 784, 784, 38, BELL },
	    { 110, 460, 523, 523, 40, BELL } },
	[SOUND_LOW] = { { 0, 240, 587, 587, 40, BELL },
	    { 200, 260, 494, 494, 40, BELL },
	    { 420, 440, 392, 392, 44, BELL } },
	[SOUND_ATTACH] = { { 0, 90, 392, 784, 34, SOFT },
	    { 85, 340, 1175, 1175, 38, BELL } },
	[SOUND_FREE] = { { 0, 200, 880, 330, 34, SOFT } },
	[SOUND_SHUTTER] = { { 0, 16, 1000, 1000, 40, NOISE },
	    { 62, 26, 1000, 1000, 34, NOISE } },
	[SOUND_SEND] = { { 0, 190, 440, 1320, 30, SOFT },
	    { 150, 130, 1760, 1760, 18, BELL } },
	[SOUND_ANSWER] = { { 0, 260, 988, 988, 36, BELL },
	    { 115, 480, 1319, 1319, 40, BELL } },
	[SOUND_FAIL] = { { 0, 170, 392, 370, 38, SOFT },
	    { 170, 280, 311, 277, 40, SOFT } },
	[SOUND_BOOP] = { { 0, 110, 494, 880, 38, SOFT } },
	[SOUND_DIZZY] = { { 0, 170, 880, 440, 32, SOFT },
	    { 160, 170, 440, 784, 32, SOFT }, { 320, 170, 784, 392, 32, SOFT },
	    { 480, 260, 392, 294, 34, SOFT } },
	[SOUND_PEEK] = { { 0, 90, 784, 988, 34, SOFT },
	    { 130, 260, 1319, 1568, 34, SOFT } },
	[SOUND_HEY] = { { 0, 100, 587, 659, 34, SOFT },
	    { 110, 170, 659, 988, 36, SOFT } }
};

static const uint8_t kinds[SOUND_COUNT] = {
	[SOUND_TAP] = KIND_TOUCH, [SOUND_KEY] = KIND_KEY,
	[SOUND_OPEN] = KIND_TOUCH, [SOUND_BACK] = KIND_TOUCH,
	[SOUND_ON] = KIND_SWITCH, [SOUND_OFF] = KIND_SWITCH,
	[SOUND_HELLO] = KIND_HELLO, [SOUND_PLUG] = KIND_CHARGER,
	[SOUND_UNPLUG] = KIND_CHARGER, [SOUND_LOW] = KIND_LOW,
	[SOUND_ATTACH] = KIND_SLOTS, [SOUND_FREE] = KIND_SLOTS,
	[SOUND_SHUTTER] = KIND_SHUTTER, [SOUND_SEND] = KIND_SEND,
	[SOUND_ANSWER] = KIND_ANSWER, [SOUND_FAIL] = KIND_FAIL,
	[SOUND_BOOP] = KIND_SPARK, [SOUND_DIZZY] = KIND_SPARK,
	[SOUND_PEEK] = KIND_SPARK, [SOUND_HEY] = KIND_SPARK
};

static struct {
	int fd;
	uint64_t finish;
} speaker = { .fd = -1 };

static uint64_t
now_ms(void)
{
	struct timespec now;

	(void)clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

/* A full turn is 2^32, and the result is within 32767. Two parabolas have an
 * error below 0.2 percent. */
static int32_t
sine(uint32_t phase)
{
	const int32_t x = (int32_t)phase >> 16;
	const int32_t y = 4 * ((x * (32768 - abs(x))) >> 15);
	const int32_t limited = y > 32767 ? 32767 : y;

	return limited + (7373 * (((limited * abs(limited)) >> 15) -
	    limited) >> 15);
}

unsigned int
sound_make(enum sound which, int16_t *samples)
{
	unsigned int length = 0;

	memset(samples, 0, SOUND_ROOM * sizeof(*samples));
	for (int n = 0; n < NOTES; n++) {
		const struct note *note = &sounds[which][n];
		const uint32_t first = note->at * (SOUND_RATE / 1000);
		const uint32_t count = note->ms * (SOUND_RATE / 1000);
		const uint32_t rise = SOUND_RATE / 250;
		uint32_t phase = 0, high = 0, noise = 20261226;

		for (uint32_t i = 0; i < count && first + i < SOUND_ROOM; i++) {
			const uint32_t hz = (uint32_t)(note->from +
			    ((int32_t)note->to - note->from) *
			    (int32_t)i / (int32_t)count);
			const uint32_t step = hz * (uint32_t)(UINT32_MAX /
			    SOUND_RATE);
			/* The sound rises in 4 ms, and goes down to zero. */
			const int32_t left = (int32_t)((count - i) * 256 /
			    count);
			int32_t power = left * left >> 8, value;

			if (i < rise)
				power = power * (int32_t)i / (int32_t)rise;
			phase += step;
			if (note->voice == NOISE) {
				noise = noise * 1103515245U + 12345U;
				value = (int32_t)noise >> 16;
			} else {
				value = sine(phase);
			}
			if (note->voice == BELL) {
				/* The high tone of a small bell ends soon. */
				high += step / 100 * 276;
				value = (value * 13 + (sine(high) >> 8) * left /
				    256 * left / 256 * (3 * 256)) / 16;
			}
			value = value * power / 256 * note->level / 100;
			value += samples[first + i];
			samples[first + i] = (int16_t)(value > 32767 ? 32767 :
			    value < -32768 ? -32768 : value);
		}
		if (first + count > length)
			length = first + count;
	}
	return length > SOUND_ROOM ? SOUND_ROOM : length;
}

void
sound_stop(void)
{
	if (speaker.fd == -1)
		return;
	/* close() waits for the rest of the sound. */
	device_silence(speaker.fd);
	(void)close(speaker.fd);
	speaker.fd = -1;
	speaker.finish = 0;
}

static void
start(enum sound which)
{
	/* The ear hears half of the power as only a little less. */
	const int32_t level = settings.sound_level * settings.sound_level;
	int16_t *samples;
	unsigned int length;

	if (level == 0)
		return;
	if (speaker.fd == -1 && (speaker.fd = device_beeper(SOUND_RATE)) == -1)
		return;
	samples = malloc(SOUND_ROOM * sizeof(*samples));
	if (samples == NULL)
		return;
	length = sound_make(which, samples);
	for (unsigned int i = 0; i < length; i++)
		samples[i] = (int16_t)(samples[i] * level / 10000);
	if (now_ms() < speaker.finish)
		device_silence(speaker.fd);
	/* The buffer of the device has room for more than one sound. */
	if (write(speaker.fd, samples, length * sizeof(*samples)) == -1)
		sound_stop();
	speaker.finish = now_ms() + length * 1000 / SOUND_RATE;
	free(samples);
}

void
sound_play(enum sound which)
{
	if ((settings.sound_kinds >> kinds[which] & 1) != 0)
		start(which);
}

void
sound_show(enum sound_kind kind)
{
	for (int i = 0; i < SOUND_COUNT; i++)
		if (kinds[i] == kind) {
			start((enum sound)i);
			break;
		}
}

int
sound_wait(void)
{
	const uint64_t now = now_ms(), end = speaker.finish + KEEP_MS;

	return speaker.fd == -1 ? -1 : now >= end ? 0 : (int)(end - now);
}

void
sound_work(void)
{
	if (sound_wait() == 0)
		sound_stop();
}
