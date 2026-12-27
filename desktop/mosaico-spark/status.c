/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/* The time, the battery and the traffic of the network for Status.qml, and the
 * tabs of the slots. */

#include <stdint.h>
#include <stdio.h>
#include <time.h>

#include "device.h"
#include "mosaico-spark.h"
#include "settings.h"
#include "status.h"
#include "translate.h"

#define POWER_MS 1000			/* the sign of the charger comes soon */
#define REST_POWER_MS 3000
#define TRAFFIC_MS 500
#define LOW_PERCENT 20
#define EMPTY_PERCENT 10		/* time for a warning */
#define ON_BATTERY (-20)		/* milliamperes, a full battery has 0 */
#define N(name) eqml_spark_node_##name
#define P(name) eqml_spark_property_##name
#define T(name) eqml_spark_text_##name

static struct {
	struct traffic last;
	int known, drawn, resting;
	int seen, plugged, empty;	/* the last look at the battery */
	struct power power;
	time_t minute;
	uint64_t power_at, traffic_at, sampled;
} s;

/* Four images of the digits, and the date. */
static int
show_rest(struct eqml_ui *ui, const struct tm *t)
{
	static const char *const days[] = {
	    QT_TRANSLATE_NOOP("Date", "Sunday"),
	    QT_TRANSLATE_NOOP("Date", "Monday"),
	    QT_TRANSLATE_NOOP("Date", "Tuesday"),
	    QT_TRANSLATE_NOOP("Date", "Wednesday"),
	    QT_TRANSLATE_NOOP("Date", "Thursday"),
	    QT_TRANSLATE_NOOP("Date", "Friday"),
	    QT_TRANSLATE_NOOP("Date", "Saturday") };
	static const char *const months[] = {
	    QT_TRANSLATE_NOOP("Date", "January"),
	    QT_TRANSLATE_NOOP("Date", "February"),
	    QT_TRANSLATE_NOOP("Date", "March"),
	    QT_TRANSLATE_NOOP("Date", "April"),
	    QT_TRANSLATE_NOOP("Date", "May"),
	    QT_TRANSLATE_NOOP("Date", "June"),
	    QT_TRANSLATE_NOOP("Date", "July"),
	    QT_TRANSLATE_NOOP("Date", "August"),
	    QT_TRANSLATE_NOOP("Date", "September"),
	    QT_TRANSLATE_NOOP("Date", "October"),
	    QT_TRANSLATE_NOOP("Date", "November"),
	    QT_TRANSLATE_NOOP("Date", "December") };
	static const size_t places[] = { N(restPage_restDigit0),
	    N(restPage_restDigit1), N(restPage_restDigit2),
	    N(restPage_restDigit3) };
	const int digits[] = { t->tm_hour / 10, t->tm_hour % 10,
	    t->tm_min / 10, t->tm_min % 10 };
	char text[64];

	for (int i = 0; i < 4; i++)
		if (eqml_ui_set_bitmap(ui, places[i],
		    eqml_spark.program->nodes[N(digits_item) +
		    eqml_spark_step_digits * (size_t)digits[i]].bitmap) == -1)
			return -1;
	(void)snprintf(text, sizeof(text), "%s, %d %s",
	    translate("Date", days[t->tm_wday]), t->tm_mday,
	    translate("Date", months[t->tm_mon]));
	return eqml_ui_set(ui, T(date), text);
}

static int
show_clock(struct eqml_ui *ui, time_t now)
{
	const struct tm *t = localtime(&now);
	const int minute = (int)(now / 60 % 63);
	char text[8] = "";

	/* A picture that stays can burn in. */
	if (eqml_ui_set_int(ui, P(restX), minute * 7 % 9 * 4 - 16) == -1 ||
	    eqml_ui_set_int(ui, P(restY), minute * 5 % 7 * 5 - 15) == -1)
		return -1;

	/* The board starts without the date. */
	if (t != NULL && device_clock_set()) {
		(void)snprintf(text, sizeof(text), "%02d:%02d", t->tm_hour % 24,
		    t->tm_min % 60);
		if (show_rest(ui, t) == -1)
			return -1;
	}
	return eqml_ui_set(ui, T(time), text);
}

enum power_event
status_power(struct eqml_ui *ui, int awake, uint64_t now)
{
	const int seen = s.seen, plugged = s.plugged, empty = s.empty;
	struct power power;

	if (now < s.power_at)
		return POWER_SAME;
	s.power_at = now + (awake ? POWER_MS : REST_POWER_MS);
	/* After an error the last values stay. */
	if (device_power(&power) == -1)
		return POWER_SAME;
	s.power = power;
	s.seen = 1;
	/* A full battery has no current with USB power. */
	s.plugged = power.milliamps > ON_BATTERY;
	s.empty = !s.plugged &&
	    power.percent <= EMPTY_PERCENT + (empty ? 2 : 0);
	if (eqml_ui_set_int(ui, P(battery), power.percent) == -1 ||
	    eqml_ui_set_int(ui, P(charging), s.plugged) == -1)
		return POWER_ERROR;
	if (seen && s.plugged != plugged)
		return s.plugged ? POWER_PLUGGED : POWER_UNPLUGGED;
	return s.empty && !empty ? POWER_LOW : POWER_SAME;
}

int
status_battery(struct power *power)
{
	*power = s.power;
	return s.plugged;
}

void
status_power_again(void)
{
	s.power_at = 0;
}

int
status_power_wait(uint64_t now)
{
	return s.power_at <= now ? 0 : (int)(s.power_at - now);
}

void
status_rest(int resting)
{
	s.resting = resting;
	/* The language can be another one now. */
	s.drawn = 0;
}

int
status_may_rest(void)
{
	if (settings.rest == REST_DARK)
		return 0;
	/* A board without a gauge has no battery. */
	return !s.seen || s.plugged || (settings.rest == REST_CLOCK &&
	    s.power.percent > LOW_PERCENT);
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
	const int minute = (int)(60 - time(NULL) % 60) * 1000;
	const int ms = s.resting ? minute : s.traffic_at <= now ? 0 :
	    (int)(s.traffic_at - now);

	return ms < minute ? ms : minute;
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
	if (!s.resting && now >= s.traffic_at) {
		s.traffic_at = now + TRAFFIC_MS;
		if (show_traffic(ui, now) == -1)
			return -1;
		changed = 1;
	}
	return changed;
}
