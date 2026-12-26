/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/* Find gestures in the samples of the acceleration sensor. */

#include <stdlib.h>
#include <string.h>

#include "motion.h"

#define STILL 500		/* between two samples, mm/s², all axes */
#define MOVED 2000		/* from the position at rest */
#define JERK 9000		/* between two samples of a shake */
#define DOWN (-7000)		/* of Z */
#define REST_MS 4000		/* without motion, before a new pick-up */
#define SHAKE_MS 1200		/* for all jerks of a shake */
#define JERKS 4
#define PAUSE_MS 3000		/* before the next shake */
#define DOWN_MS 800

static struct {
	int known, armed, moved, jerks, down;
	int last[3], rest[3];	/* the rest is the position before a pick-up */
	int32_t slow[2];	/* X and Y, times 32 */
	uint64_t still_at, jerk_at, shaken_at, down_at;
} m;

static int
distance(const int a[3], const int b[3])
{
	return abs(a[0] - b[0]) + abs(a[1] - b[1]) + abs(a[2] - b[2]);
}

static int
limited(int value, int limit)
{
	return value < -limit ? -limit : value > limit ? limit : value;
}

/* The eyes go back slowly, thus a board that leans on something looks ahead. */
static struct look
follow(const int sample[3])
{
	struct look look;
	int from[2];

	for (int i = 0; i < 2; i++) {
		from[i] = sample[i] - m.slow[i] / 32;
		m.slow[i] += from[i];
	}
	/* A small lean is noise. */
	look.x = abs(from[1]) < 700 ? 0 : limited(from[1] / 300, 14);
	look.y = abs(from[0]) < 700 ? 0 : limited(from[0] / 300, 10);
	return look;
}

static int
shaken(int change, uint64_t now)
{
	if (change < JERK)
		return 0;
	if (now - m.jerk_at > SHAKE_MS)
		m.jerks = 0;
	if (m.jerks++ == 0)
		m.jerk_at = now;
	if (m.jerks < JERKS || (m.shaken_at != 0 &&
	    now - m.shaken_at < PAUSE_MS))
		return 0;
	m.jerks = 0;
	m.shaken_at = now;
	return 1;
}

enum motion
motion_step(const int sample[3], uint64_t now, struct look *look)
{
	int change;

	if (!m.known) {
		m.known = 1;
		m.still_at = m.down_at = now;
		memcpy(m.last, sample, sizeof(m.last));
		for (int i = 0; i < 2; i++)
			m.slow[i] = sample[i] * 32;
	}
	change = distance(sample, m.last);
	memcpy(m.last, sample, sizeof(m.last));
	*look = follow(sample);

	if (sample[2] > DOWN)
		m.down_at = now;
	if (m.down && sample[2] > 0) {
		m.down = m.armed = 0;
		m.still_at = now;
		return MOTION_FACE_UP;
	}
	if (!m.down && now - m.down_at >= DOWN_MS) {
		m.down = 1;
		return MOTION_FACE_DOWN;
	}
	if (m.down)
		return MOTION_NONE;

	if (shaken(change, now)) {
		m.armed = 0;
		m.still_at = now;
		return MOTION_SHAKEN;
	}
	if (m.armed && distance(sample, m.rest) > MOVED) {
		/* A knock on the table is over at the next sample. */
		if (++m.moved < 2)
			return MOTION_NONE;
		m.armed = m.moved = 0;
		m.still_at = now;
		return MOTION_PICKED;
	}
	m.moved = 0;
	if (change > STILL) {
		m.still_at = now;
	} else if (now - m.still_at >= REST_MS) {
		m.armed = 1;
		memcpy(m.rest, sample, sizeof(m.rest));
	}
	return MOTION_NONE;
}
