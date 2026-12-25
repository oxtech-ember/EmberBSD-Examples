/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/* The time, the battery and the traffic of the network, above the ring. */

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

#include "device.h"
#include "translate.h"
#include "mosaico-spark.h"
#include "panel.h"
#include "status.h"

#define POWER_MS 10000
#define TRAFFIC_MS 500
#define LOW 20		/* percent */
/* The pictures have the size of their images in Spark.qml. */
#define CLOCK_WIDTH 60
#define CLOCK_HEIGHT 26
#define POWER_WIDTH 90
#define POWER_HEIGHT 26
#define SLOT_WIDTH 56
#define SLOT_HEIGHT 64
#define TRAFFIC_WIDTH 130
#define TRAFFIC_HEIGHT 24

struct point {
	int8_t x, y;
};

static uint16_t clock_pixels[CLOCK_WIDTH * CLOCK_HEIGHT];
static uint16_t power_pixels[POWER_WIDTH * POWER_HEIGHT];
static uint16_t traffic_pixels[TRAFFIC_WIDTH * TRAFFIC_HEIGHT];
static const struct eqml_bitmap clock_picture = {
	.width = CLOCK_WIDTH, .height = CLOCK_HEIGHT, .pixels = clock_pixels,
	.pixel_count = CLOCK_WIDTH * CLOCK_HEIGHT
};
static const struct eqml_bitmap power_picture = {
	.width = POWER_WIDTH, .height = POWER_HEIGHT, .pixels = power_pixels,
	.pixel_count = POWER_WIDTH * POWER_HEIGHT
};
static const struct eqml_bitmap traffic_picture = {
	.width = TRAFFIC_WIDTH, .height = TRAFFIC_HEIGHT,
	.pixels = traffic_pixels,
	.pixel_count = TRAFFIC_WIDTH * TRAFFIC_HEIGHT
};

static struct {
	struct power power;
	struct traffic last;
	unsigned int up, down;	/* KB per second on the screen */
	int known, drawn;
	time_t minute;
	uint64_t power_at, traffic_at, sampled;
} s;

static void
fill(uint16_t *pixels, int stride, int x, int y, int width, int height,
    uint16_t color)
{
	for (int j = y; j < y + height; j++)
		for (int i = x; i < x + width; i++)
			pixels[j * stride + i] = color;
}

/* Fill a shape of straight lines. Four samples in each direction decide how
 * much of a pixel is inside. */
static void
shape(uint16_t *pixels, int stride, int x, int y, int width, int height,
    const struct point *points, size_t count, uint16_t color)
{
	for (int j = 0; j < height * 4; j += 4) {
		for (int i = 0; i < width * 4; i += 4) {
			uint16_t *out = pixels + (y + j / 4) * stride + x +
			    i / 4;
			unsigned int samples = 0;

			for (int k = 0; k < 16; k++) {
				/* Units of 1/8 pixel. */
				const int px = 2 * (i + k % 4) + 1;
				const int py = 2 * (j + k / 4) + 1;
				int inside = 0;

				for (size_t a = 0, b = count - 1; a < count;
				    b = a++) {
					const int ax = points[a].x * 8;
					const int ay = points[a].y * 8;
					const int bx = points[b].x * 8;
					const int by = points[b].y * 8;
					const int side = (bx - ax) * (py - ay) -
					    (px - ax) * (by - ay);

					if ((ay > py) != (by > py) &&
					    (by > ay ? side > 0 : side < 0))
						inside = !inside;
				}
				samples += (unsigned int)inside;
			}
			*out = panel_blend(*out, color, samples * 63 / 16);
		}
	}
}

static void
draw_clock(time_t now)
{
	const struct tm *t = localtime(&now);
	char text[8];

	fill(clock_pixels, CLOCK_WIDTH, 0, 0, CLOCK_WIDTH, CLOCK_HEIGHT, BG);
	/* The board starts without the date. */
	if (t == NULL || !device_clock_set())
		return;
	(void)snprintf(text, sizeof(text), "%02d:%02d", t->tm_hour % 24,
	    t->tm_min % 60);
	panel_label(clock_pixels, CLOCK_WIDTH, CLOCK_HEIGHT, 0, 2, text, CREAM);
}

static void
draw_power(void)
{
	static const struct point bolt[] = { { 7, 0 }, { 1, 9 }, { 5, 9 },
	    { 3, 16 }, { 9, 7 }, { 5, 7 } };
	static const struct point edge[] = { { 8, 0 }, { 0, 11 }, { 5, 11 },
	    { 3, 18 }, { 12, 7 }, { 7, 7 } };
	const int x = POWER_WIDTH - 33, y = 5, percent = s.power.percent;
	/* The gauge gives a positive current into the battery. */
	const int charging = s.power.milliamps > 0;
	const uint16_t color = charging ? MINT : percent <= LOW ? ORANGE :
	    CREAM;
	char text[16];
	int width;

	fill(power_pixels, POWER_WIDTH, 0, 0, POWER_WIDTH, POWER_HEIGHT, BG);
	if (percent < 0)
		return;
	(void)snprintf(text, sizeof(text), "%d %%", percent);
	width = panel_text_width(SMALL, text);
	panel_label(power_pixels, POWER_WIDTH, POWER_HEIGHT, x - 6 - width, 2,
	    text, color);
	fill(power_pixels, POWER_WIDTH, x, y, 29, 16, MUTED);
	fill(power_pixels, POWER_WIDTH, x + 2, y + 2, 25, 12, BG);
	fill(power_pixels, POWER_WIDTH, x + 29, y + 5, 3, 6, MUTED);
	width = (21 * percent + 50) / 100;
	fill(power_pixels, POWER_WIDTH, x + 4, y + 4, width < 1 ? 1 : width, 8,
	    color);
	if (charging) {
		shape(power_pixels, POWER_WIDTH, x + 8, y - 1, 12, 18, edge, 6,
		    BG);
		shape(power_pixels, POWER_WIDTH, x + 9, y, 10, 16, bolt, 6,
		    CREAM);
	}
}

static void
draw_traffic(void)
{
	static const struct point arrows[2][7] = {
	    { { 5, 0 }, { 10, 6 }, { 7, 6 }, { 7, 13 }, { 3, 13 }, { 3, 6 },
	    { 0, 6 } },
	    { { 5, 13 }, { 10, 7 }, { 7, 7 }, { 7, 0 }, { 3, 0 }, { 3, 7 },
	    { 0, 7 } } };
	const char *const unit = translate("Status", "KB/s");
	const unsigned int rates[2] = { s.up, s.down };
	int x = TRAFFIC_WIDTH, widths[2];
	char text[2][12];

	fill(traffic_pixels, TRAFFIC_WIDTH, 0, 0, TRAFFIC_WIDTH, TRAFFIC_HEIGHT,
	    BG);
	if (!s.known)
		return;
	/* From right to left: the unit needs a rate and enough room. */
	for (int i = 0; i < 2; i++) {
		(void)snprintf(text[i], sizeof(text[i]), "%u", rates[i]);
		widths[i] = rates[i] == 0 ? 0 :
		    panel_text_width(SMALL, text[i]) + 3;
	}
	if (s.up != 0 || s.down != 0) {
		const int width = panel_text_width(SMALL, unit) + 4;

		if (34 + widths[0] + widths[1] + width <= x) {
			x -= width;
			panel_label(traffic_pixels, TRAFFIC_WIDTH,
			    TRAFFIC_HEIGHT, x + 4, 0, unit, MUTED);
		}
	}
	for (int i = 1; i >= 0; i--) {
		if (rates[i] == 0)
			continue;
		x -= widths[i];
		panel_label(traffic_pixels, TRAFFIC_WIDTH, TRAFFIC_HEIGHT,
		    x + 3, 0, text[i], CREAM);
		x -= 11;
		shape(traffic_pixels, TRAFFIC_WIDTH, x, 5, 10, 13, arrows[i], 7,
		    i == 0 ? ORANGE : MINT);
		x -= 7;
	}
}

int
status_slot(struct eqml_ui *ui, enum side side, int port, int live)
{
	static uint16_t pixels[2][SLOT_WIDTH * SLOT_HEIGHT];
	static const struct eqml_bitmap pictures[2] = {
		{ .width = SLOT_WIDTH, .height = SLOT_HEIGHT,
		    .pixels = pixels[0], .pixel_count = SLOT_WIDTH * SLOT_HEIGHT },
		{ .width = SLOT_WIDTH, .height = SLOT_HEIGHT,
		    .pixels = pixels[1], .pixel_count = SLOT_WIDTH * SLOT_HEIGHT }
	};
	static const size_t nodes[2][3] = {
		{ eqml_spark_node_leftEmpty, eqml_spark_node_leftUsed,
		    eqml_spark_node_leftPicture },
		{ eqml_spark_node_rightEmpty, eqml_spark_node_rightUsed,
		    eqml_spark_node_rightPicture }
	};
	uint16_t *p = pixels[side];

	if (port != PORT_NONE) {
		const char *tag = port_tag(port);

		fill(p, SLOT_WIDTH, 0, 0, SLOT_WIDTH, SLOT_HEIGHT, CARD);
		panel_sign(p, SLOT_WIDTH, (SLOT_WIDTH - 28) / 2, 2,
		    port_icon(port), CREAM);
		panel_label(p, SLOT_WIDTH, SLOT_HEIGHT, (SLOT_WIDTH -
		    panel_text_width(SMALL, tag)) / 2, 38, tag,
		    live ? MINT : MUTED);
	}
	if (eqml_ui_set_visible(ui, nodes[side][0], port == PORT_NONE) == -1 ||
	    eqml_ui_set_visible(ui, nodes[side][1], port != PORT_NONE) == -1)
		return -1;
	return port == PORT_NONE ? 0 : eqml_ui_set_bitmap(ui, nodes[side][2],
	    &pictures[side]);
}

int
status_wait(uint64_t now)
{
	const uint64_t at = s.power_at < s.traffic_at ? s.power_at :
	    s.traffic_at;

	return at <= now ? 0 : (int)(at - now);
}

int
status_work(struct eqml_ui *ui, uint64_t now)
{
	const time_t clock = time(NULL);
	int changed = 0;

	if (!s.drawn || clock / 60 != s.minute) {
		s.minute = clock / 60;
		draw_clock(clock);
		if (eqml_ui_set_bitmap(ui, eqml_spark_node_statusClock,
		    &clock_picture) == -1)
			return -1;
		changed = 1;
	}
	if (now >= s.power_at) {
		const struct power old = s.power;

		device_power(&s.power);
		s.power_at = now + POWER_MS;
		if (!s.drawn || old.percent != s.power.percent ||
		    (old.milliamps > 0) != (s.power.milliamps > 0)) {
			draw_power();
			if (eqml_ui_set_bitmap(ui, eqml_spark_node_statusPower,
			    &power_picture) == -1)
				return -1;
			changed = 1;
		}
	}
	if (now >= s.traffic_at) {
		const int known = s.known;
		const unsigned int up = s.up, down = s.down;
		struct traffic t;

		s.known = device_traffic(&t) == 0;
		s.up = s.down = 0;
		/* After a dark screen the last sample is too old. */
		if (s.known && known && now > s.sampled &&
		    now - s.sampled < 4 * TRAFFIC_MS) {
			const uint64_t ms = now - s.sampled;

			s.up = (unsigned int)((t.sent - s.last.sent) * 1000 /
			    ms / 1024);
			s.down = (unsigned int)((t.received -
			    s.last.received) * 1000 / ms / 1024);
		}
		s.last = t;
		s.sampled = now;
		s.traffic_at = now + TRAFFIC_MS;
		if (!s.drawn || known != s.known || up != s.up ||
		    down != s.down) {
			draw_traffic();
			if (eqml_ui_set_bitmap(ui,
			    eqml_spark_node_statusTraffic,
			    &traffic_picture) == -1)
				return -1;
			changed = 1;
		}
	}
	s.drawn = 1;
	return changed;
}
