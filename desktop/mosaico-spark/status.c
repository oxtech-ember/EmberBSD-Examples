/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/* The time, the battery and the traffic of the network for Status.qml, and the
 * tabs of the slots. */

#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "device.h"
#include "mosaico-spark.h"
#include "status.h"

#define POWER_MS 10000
#define TRAFFIC_MS 500
#define N(name) eqml_spark_node_##name
#define P(name) eqml_spark_property_##name
#define T(name) eqml_spark_text_##name

static struct {
	struct traffic last;
	int known, drawn;
	time_t minute;
	uint64_t power_at, traffic_at, sampled;
} s;

static int
show_clock(struct eqml_ui *ui, time_t now)
{
	const struct tm *t = localtime(&now);
	char text[8] = "";

	/* The board starts without the date. */
	if (t != NULL && device_clock_set())
		(void)snprintf(text, sizeof(text), "%02d:%02d", t->tm_hour % 24,
		    t->tm_min % 60);
	return eqml_ui_set(ui, T(time), text);
}

static int
show_power(struct eqml_ui *ui)
{
	struct power power;

	device_power(&power);
	/* The gauge gives a positive current into the battery. */
	return eqml_ui_set_int(ui, P(battery), power.percent) == -1 ? -1 :
	    eqml_ui_set_int(ui, P(charging), power.milliamps > 0);
}

static int
show_traffic(struct eqml_ui *ui, uint64_t now)
{
	const int known = s.known;
	uint64_t up = 0, down = 0;
	struct traffic t;

	s.known = device_traffic(&t) == 0;
	/* After a dark screen the last sample is too old. */
	if (s.known && known && now > s.sampled &&
	    now - s.sampled < 4 * TRAFFIC_MS) {
		const uint64_t ms = now - s.sampled;

		up = (t.sent - s.last.sent) * 1000 / ms / 1024;
		down = (t.received - s.last.received) * 1000 / ms / 1024;
	}
	s.last = t;
	s.sampled = now;
	return eqml_ui_set_int(ui, P(upload), (int32_t)up) == -1 ? -1 :
	    eqml_ui_set_int(ui, P(download), (int32_t)down);
}

int
status_slot(struct eqml_ui *ui, enum side side, int port, int live)
{
	const int left = side == SIDE_LEFT;

	if (port != PORT_NONE && (eqml_ui_set_bitmap(ui, left ?
	    N(leftPicture) : N(rightPicture), port_tab_icon(port)) == -1 ||
	    eqml_ui_set_int(ui, left ? P(leftLive) : P(rightLive),
	    live) == -1))
		return -1;
	return eqml_ui_set(ui, left ? T(leftTag) : T(rightTag),
	    port == PORT_NONE ? "" : port_tag(port));
}

int
status_wait(uint64_t now)
{
	const uint64_t at = s.power_at < s.traffic_at ? s.power_at :
	    s.traffic_at;

	return at <= now ? 0 : (int)(at - now);
}

/* The Runtime draws only what is different. */
int
status_work(struct eqml_ui *ui, uint64_t now)
{
	const time_t clock = time(NULL);
	int changed = 0;

	if (!s.drawn || clock / 60 != s.minute) {
		s.minute = clock / 60;
		if (show_clock(ui, clock) == -1)
			return -1;
		changed = s.drawn = 1;
	}
	if (now >= s.power_at) {
		s.power_at = now + POWER_MS;
		if (show_power(ui) == -1)
			return -1;
		changed = 1;
	}
	if (now >= s.traffic_at) {
		s.traffic_at = now + TRAFFIC_MS;
		if (show_traffic(ui, now) == -1)
			return -1;
		changed = 1;
	}
	return changed;
}
