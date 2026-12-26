/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/mman.h>

#include <stdlib.h>
#include <string.h>

#include "mosaico-spark.h"
#include "mosaico-spark-kit.h"
#include "panel.h"

#define SIZE 480
#define STRIP 40
#define STRIPS (SIZE / STRIP)
#define ICON 28
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define SHEET 640	/* the widest sheet of icons */

static uint16_t *pixels;
static uint8_t *icons;	/* 0 to 63 */
static struct eqml_bitmap strips[STRIPS];
static unsigned int dirty;	/* a bit for each strip */
static int clip_top, clip_bottom = SIZE;

static const size_t nodes[STRIPS] = {
	eqml_spark_node_strip0, eqml_spark_node_strip1, eqml_spark_node_strip2,
	eqml_spark_node_strip3, eqml_spark_node_strip4, eqml_spark_node_strip5,
	eqml_spark_node_strip6, eqml_spark_node_strip7, eqml_spark_node_strip8,
	eqml_spark_node_strip9, eqml_spark_node_strip10,
	eqml_spark_node_strip11
};

/* In the order of enum font. */
static const size_t fonts[] = { eqml_kit_node_small, eqml_kit_node_bold,
	eqml_kit_node_title };

/* The compiler packs the images, so read all icons one time. */
static int
open_icons(void)
{
	const struct eqml_bitmap *b =
	    eqml_kit.program->nodes[eqml_kit_node_icons].bitmap;
	uint16_t line[SHEET];

	icons = malloc((size_t)b->width * b->height);
	if (icons == NULL)
		return -1;
	for (uint16_t y = 0; y < b->height; y++) {
		eqml_bitmap_read(b, y, 0, b->width, line);
		for (size_t x = 0; x < b->width; x++)
			icons[(size_t)y * b->width + x] = line[x] >> 5 & 63;
	}
	return 0;
}

int
panel_open(void)
{
	size_t i;

	if (pixels != NULL)
		return 0;
	if (open_icons() == -1)
		return -1;
	pixels = mmap(NULL, SIZE * SIZE * sizeof(*pixels),
	    PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (pixels == MAP_FAILED) {
		pixels = NULL;
		free(icons);
		icons = NULL;
		return -1;
	}
	for (i = 0; i < STRIPS; i++)
		strips[i] = (struct eqml_bitmap){ .width = SIZE,
		    .height = STRIP, .pixels = pixels + i * STRIP * SIZE,
		    .pixel_count = STRIP * SIZE };
	panel_clip(0, SIZE);
	return 0;
}

void
panel_close(struct eqml_ui *ui)
{
	size_t i;

	if (pixels == NULL)
		return;
	for (i = 0; i < STRIPS; i++)
		(void)eqml_ui_set_bitmap(ui, nodes[i], NULL);
	(void)munmap(pixels, SIZE * SIZE * sizeof(*pixels));
	pixels = NULL;
	free(icons);
	icons = NULL;
	dirty = 0;
}

void
panel_clip(int top, int bottom)
{
	clip_top = top;
	clip_bottom = bottom;
}

uint16_t
panel_blend(uint16_t below, uint16_t color, unsigned int alpha)
{
	/* The mask has 64 levels, like the green part of a pixel. */
	const uint32_t spread = 0x07e0f81f;
	uint32_t b = (below | (uint32_t)below << 16) & spread;
	const uint32_t c = (color | (uint32_t)color << 16) & spread;

	b = (b + (((c - b) * (alpha >> 1)) >> 5)) & spread;
	return (uint16_t)(b | b >> 16);
}

/* Clip a block of rows. Return zero if none is visible. */
static int
rows(int *y, int *height, int *skip)
{
	int end = *y + *height;

	*skip = *y < clip_top ? clip_top - *y : 0;
	*y += *skip;
	if (end > clip_bottom)
		end = clip_bottom;
	*height = end - *y;
	if (pixels == NULL || *height <= 0)
		return 0;
	for (int i = *y / STRIP; i <= (end - 1) / STRIP; i++)
		dirty |= 1U << i;
	return 1;
}

void
panel_fill(int x, int y, int width, int height, uint16_t color)
{
	int skip;

	if (x < 0) {
		width += x;
		x = 0;
	}
	if (width > SIZE - x)
		width = SIZE - x;
	if (width <= 0 || !rows(&y, &height, &skip))
		return;
	for (; height > 0; height--, y++)
		for (int i = 0; i < width; i++)
			pixels[y * SIZE + x + i] = color;
}

/* How much of a pixel is in a corner, from 0 to 63: 4 x 4 samples. */
static unsigned int
corner(int x, int y, int radius)
{
	unsigned int count = 0;

	for (int j = 0; j < 4; j++) {
		for (int i = 0; i < 4; i++) {
			const int dx = 8 * (radius - x) - 2 * i - 1;
			const int dy = 8 * (radius - y) - 2 * j - 1;

			count += dx * dx + dy * dy <= 64 * radius * radius;
		}
	}
	return count * 63 / 16;
}

void
panel_round(int x, int y, int width, int height, int radius, uint16_t color)
{
	int top = y, all = height, skip;

	panel_fill(x, y + radius, width, height - 2 * radius, color);
	panel_fill(x + radius, y, width - 2 * radius, radius, color);
	panel_fill(x + radius, y + height - radius, width - 2 * radius, radius,
	    color);
	if (!rows(&top, &all, &skip))
		return;
	for (int j = 0; j < radius; j++) {
		for (int i = 0; i < radius; i++) {
			const unsigned int alpha = corner(i, j, radius);
			const int ys[2] = { y + j, y + height - 1 - j };

			for (int k = 0; alpha != 0 && k < 2; k++) {
				uint16_t *row = pixels + ys[k] * SIZE;

				if (ys[k] < clip_top || ys[k] >= clip_bottom)
					continue;
				row[x + i] = alpha == 63 ? color :
				    panel_blend(row[x + i], color, alpha);
				row[x + width - 1 - i] = alpha == 63 ? color :
				    panel_blend(row[x + width - 1 - i],
				    color, alpha);
			}
		}
	}
}

void
panel_icon(enum icon which, int x, int y, uint16_t color)
{
	const int width =
	    eqml_kit.program->nodes[eqml_kit_node_icons].bitmap->width;
	int height = ICON, skip;

	if (x < 0 || x + ICON > SIZE || !rows(&y, &height, &skip))
		return;
	for (int j = 0; j < height; j++) {
		const uint8_t *in = icons + (skip + j) * width +
		    (int)which * ICON;
		uint16_t *out = pixels + (y + j) * SIZE + x;

		for (int i = 0; i < ICON; i++)
			if (in[i] > 1)
				out[i] = panel_blend(out[i], color, in[i]);
	}
}

/* Names of networks and cut texts can have wrong bytes. Put a "?" there, because
 * the Runtime refuses the text. */
static const char *
readable(const char *utf8)
{
	static char copy[2100];
	size_t from = 0, to = 0;
	uint32_t code;

	while (utf8[from] != '\0') {
		const size_t size = eqml_next_letter(utf8 + from, &code);

		if (size == 0)
			break;
		from += size;
	}
	if (utf8[from] == '\0')
		return utf8;
	for (from = 0; utf8[from] != '\0' && to + 4 < sizeof(copy);) {
		const size_t size = eqml_next_letter(utf8 + from, &code);

		if (size == 0) {
			copy[to++] = '?';
			from++;
		} else {
			memcpy(copy + to, utf8 + from, size);
			to += size;
			from += size;
		}
	}
	copy[to] = '\0';
	return copy;
}

static struct eqml_text
styled(enum font font, int x, int y, const char *text, uint16_t color)
{
	const struct eqml_font *f =
	    eqml_kit.program->nodes[fonts[font]].layout.font;
	static int above[COUNT(fonts)];

	/* A place on a page is that of the highest letter, not of the line. */
	if (above[font] == 0) {
		above[font] = f->line_height;
		for (size_t i = 0; i < f->glyph_count; i++)
			if (f->glyphs[i].height != 0 &&
			    f->glyphs[i].top < above[font])
				above[font] = f->glyphs[i].top;
	}
	return (struct eqml_text){ .prefix = readable(text), .binding = -1, .x = x,
	    .y = y - above[font], .color = color, .pixel_size = 16,
	    .layout = { .font = f } };
}

/* Return the row after the text. */
static int
draw(const struct eqml_text *text)
{
	const struct eqml_region region = { 0, (uint16_t)clip_top, SIZE,
	    (uint16_t)(clip_bottom - clip_top) };
	struct eqml_text_shape shape;
	int y = text->y, height, skip;

	if (eqml_text_shape(NULL, NULL, text, &shape) == -1)
		return y;
	height = (int)shape.height;
	if (rows(&y, &height, &skip))
		(void)eqml_text_draw(text, pixels, SIZE, &region);
	return text->y + (int)shape.height;
}

int
panel_text_width(enum font font, const char *utf8)
{
	const struct eqml_text text = styled(font, 0, 0, utf8, 0);
	struct eqml_text_shape shape;

	return eqml_text_shape(NULL, NULL, &text, &shape) == -1 ? 0 :
	    (int)shape.width;
}

int
panel_text(enum font font, int x, int y, int limit, const char *utf8,
    uint16_t color)
{
	struct eqml_text text = styled(font, x, y, utf8, color);
	int width = panel_text_width(font, utf8);

	if (width > limit) {
		text.layout.width = (uint16_t)limit;
		text.layout.elide = 1;
		width = limit;
	}
	(void)draw(&text);
	return x + width;
}

int
panel_lines(int x, int y, int width, int step, unsigned int limit,
    enum eqml_align align, const char *utf8, uint16_t color)
{
	struct eqml_text text = styled(SMALL, x, y, utf8, color);

	if (*utf8 == '\0')
		return y;
	text.layout.width = (uint16_t)width;
	text.layout.line_height = (uint8_t)step;
	text.layout.max_lines = (uint8_t)limit;
	text.layout.align = (uint8_t)align;
	text.layout.wrap = EQML_WRAP;
	text.layout.elide = 1;
	return draw(&text) + y - text.y;
}

void
panel_label(uint16_t *out, int width, int height, int x, int y,
    const char *utf8, uint16_t color)
{
	const struct eqml_text text = styled(SMALL, x, y, utf8, color);
	const struct eqml_region all = { 0, 0, (uint16_t)width,
	    (uint16_t)height };

	(void)eqml_text_draw(&text, out, (size_t)width, &all);
}

void
panel_sign(uint16_t *out, int width, int x, int y, enum icon icon,
    uint16_t color)
{
	const struct eqml_bitmap *mask =
	    eqml_kit.program->nodes[eqml_kit_node_icons].bitmap;
	uint16_t line[ICON];

	for (int j = 0; j < ICON; j++) {
		eqml_bitmap_read(mask, (uint16_t)j, (uint16_t)(icon * ICON),
		    ICON, line);
		for (int i = 0; i < ICON; i++) {
			uint16_t *p = out + (y + j) * width + x + i;

			*p = panel_blend(*p, color, line[i] >> 5 & 63);
		}
	}
}

int
panel_from(struct eqml_ui *ui, int top)
{
	for (int i = 0; i < STRIPS; i++)
		if (eqml_ui_set_visible(ui, nodes[i], i * STRIP >= top) == -1)
			return -1;
	return 0;
}

int
panel_show(struct eqml_ui *ui)
{
	for (size_t i = 0; i < STRIPS; i++)
		if ((dirty & 1U << i) != 0 &&
		    eqml_ui_set_bitmap(ui, nodes[i], &strips[i]) == -1)
			return -1;
	dirty = 0;
	return 0;
}
