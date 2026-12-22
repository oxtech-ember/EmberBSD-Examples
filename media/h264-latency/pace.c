/* SPDX-License-Identifier: MIT
 * Copyright (c) 2026 EmberBSD contributors (AI-assisted).
 * Phase lock of the screen refresh to the arrival of video frames.
 */
#include <math.h>
#include <string.h>

#include <xf86drm.h>

#include "pace.h"

/* Interface of <drm/ember_drm_refresh.h> in the EmberBSD kernel. */
struct drm_ember_refresh {
	uint32_t flags;
	int32_t offset_ns, min_ns, max_ns;
	uint32_t period_ns, step_ns;
};
#define EMBER_REFRESH 0x00
#define EMBER_REFRESH_SET 1

static int fd = -1;
static struct drm_ember_refresh limit;
static double mean, slack, source, trim, carry;
static int64_t last_pts;
static int32_t applied;
static unsigned frames;
static int locked;

static double
wrap(double us)
{
	return remainder(us, limit.period_ns / 1000.0);
}

static void
apply(double ns)
{
	struct drm_ember_refresh r = {.flags = EMBER_REFRESH_SET};

	/* Whole steps only. The remainder goes to the next frame. */
	carry += ns;
	r.offset_ns = (int32_t)floor(carry / limit.step_ns) *
	    (int32_t)limit.step_ns;
	carry -= r.offset_ns;
	if (r.offset_ns == applied)
		return;
	if (drmCommandWriteRead(fd, EMBER_REFRESH, &r, sizeof(r))) {
		/* Another program controls the refresh. */
		fd = -1;
		locked = 0;
	}
	applied = r.offset_ns;
}

void
pace_open(int card)
{
	if (drmCommandWriteRead(card, EMBER_REFRESH, &limit, sizeof(limit)) == 0 &&
	    limit.period_ns && limit.step_ns)
		fd = card;
}

int
pace_locked(void)
{
	return locked;
}

void
pace_frame(int64_t pts, int64_t arrival, int64_t flip, int64_t need)
{
	const double period = limit.period_ns / 1000.0;
	double phase = (double)(flip - arrival), step, base, error, other, d;
	double low = limit.min_ns / 1000.0, high = limit.max_ns / 1000.0;

	if (fd < 0)
		return;
	/* The offset that makes a whole number of periods per frame. */
	step = (double)(pts - last_pts) / 0.09;
	last_pts = pts;
	if (frames == 0 || step <= 0 || step > 500000) {
		frames = 1;
		mean = phase;
		slack = 0;
		return;
	}
	base = fmax(1, round(step / period));
	step = step / base - period;
	if (step < low - period / 20 || step > high + period / 20) {
		/* The screen cannot follow this rate. */
		locked = 0;
		apply(0);
		return;
	}
	source += (step - source) / (++frames < 64 ? frames : 64);

	/* Mean time from arrival to refresh, and the delay of the slow frames. */
	d = wrap(phase - mean);
	mean += d / 16;
	slack = fmax(slack * 0.997, fmin(-d, 5000));
	error = wrap((double)need + slack - mean);
	base = fmin(fmax(source + trim, low), high);
	/* Go the way that takes less time. */
	if (fabs(error) > period / 4) {
		other = error > 0 ? error - period : error + period;
		if (fabs(other) / fmax(other > 0 ? high - base : base - low, 0.1) <
		    fabs(error) / fmax(error > 0 ? high - base : base - low, 0.1))
			error = other;
	}
	/* A slow frame moves the target. It does not end the lock. */
	locked = fabs(error) < (locked ? 5000 : 1500);
	if (locked)
		trim = fmin(fmax(trim + error * 0.0005, -20), 20);
	apply(1000 * fmin(fmax(base + error * 0.04, low), high));
}
