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
#define MASK_WIDTH 640	/* the widest sheet of letters or icons */

static uint16_t *pixels;
static uint8_t *masks[8];	/* the letters and icons, 0 to 63 */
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

static const struct {
	size_t node;
	const struct glyph *glyphs;
	size_t count;
	int height;
} fonts[] = {
	{ eqml_kit_node_fontSmall, font_small,
	    sizeof(font_small) / sizeof(font_small[0]), FONT_SMALL_HEIGHT },
	{ eqml_kit_node_fontBold, font_bold,
	    sizeof(font_bold) / sizeof(font_bold[0]), FONT_BOLD_HEIGHT },
	{ eqml_kit_node_fontTitle, font_title,
	    sizeof(font_title) / sizeof(font_title[0]), FONT_TITLE_HEIGHT }
};

/* Chinese letters are squares. There are thousands, so the program reads only
 * those that it needs: 2 bits for a pixel, after the sorted codes. */
#define HAN 0x2e80
static const uint8_t han_small[] = {
#embed "kit/han-small.bin"
};
static const uint8_t han_bold[] = {
#embed "kit/han-bold.bin"
};
static const uint8_t han_title[] = {
#embed "kit/han-title.bin"
};
/* In the order of enum font. */
static const struct han {
	const uint8_t *data;
	size_t count;
	int size, height, top;
} hans[] = {
	{ han_small, HAN_SMALL_COUNT, HAN_SMALL_SIZE, HAN_SMALL_HEIGHT,
	    HAN_SMALL_TOP },
	{ han_bold, HAN_BOLD_COUNT, HAN_BOLD_SIZE, HAN_BOLD_HEIGHT,
	    HAN_BOLD_TOP },
	{ han_title, HAN_TITLE_COUNT, HAN_TITLE_SIZE, HAN_TITLE_HEIGHT,
	    HAN_TITLE_TOP }
};

/* The compiler packs the images. A letter needs a part of many rows, so read
 * all of them one time. */
static int
open_masks(void)
{
	const struct eqml_program *kit = eqml_kit.program;
	uint16_t line[MASK_WIDTH];

	for (size_t i = 0; i < kit->node_count && i < 8; i++) {
		const struct eqml_bitmap *b = kit->nodes[i].bitmap;

		if (kit->nodes[i].kind != EQML_NODE_IMAGE || b->width > MASK_WIDTH)
			continue;
		masks[i] = malloc((size_t)b->width * b->height);
		if (masks[i] == NULL)
			return -1;
		for (uint16_t y = 0; y < b->height; y++) {
			eqml_bitmap_read(b, y, 0, b->width, line);
			for (size_t x = 0; x < b->width; x++)
				masks[i][(size_t)y * b->width + x] =
				    line[x] >> 5 & 63;
		}
	}
	return 0;
}

static void
close_masks(void)
{
	for (size_t i = 0; i < 8; i++) {
		free(masks[i]);
		masks[i] = NULL;
	}
}

int
panel_open(void)
{
	size_t i;

	if (pixels != NULL)
		return 0;
	if (open_masks() == -1) {
		close_masks();
		return -1;
	}
	pixels = mmap(NULL, SIZE * SIZE * sizeof(*pixels),
	    PROT_READ | PROT_WRITE, MAP_ANON | MAP_PRIVATE, -1, 0);
	if (pixels == MAP_FAILED) {
		pixels = NULL;
		close_masks();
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
	close_masks();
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

/* Paint a color through a part of a mask. */
static void
stamp(size_t node, int from_x, int from_y, int width, int height, int x, int y,
    uint16_t color)
{
	const struct eqml_bitmap *mask = eqml_kit.program->nodes[node].bitmap;
	int skip;

	if (x < 0 || x + width > SIZE || !rows(&y, &height, &skip))
		return;
	from_y += skip;
	for (; height > 0; height--, y++, from_y++) {
		const uint8_t *in = masks[node] + from_y * mask->width +
		    from_x;
		uint16_t *out = pixels + y * SIZE + x;

		for (int i = 0; i < width; i++) {
			const unsigned int alpha = in[i];

			if (alpha > 60)
				out[i] = color;
			else if (alpha > 1)
				out[i] = panel_blend(out[i], color, alpha);
		}
	}
}

void
panel_icon(enum icon which, int x, int y, uint16_t color)
{
	stamp(eqml_kit_node_icons, (int)which * ICON, 0, ICON, ICON, x, y,
	    color);
}

/* Take one character. A wrong sequence gives one unknown character. */
static uint32_t
next_code(const char **text)
{
	const unsigned char *s = (const unsigned char *)*text;
	uint32_t code = *s++;
	int more = code < 0x80 ? 0 : (code & 0xe0) == 0xc0 ? 1 :
	    (code & 0xf0) == 0xe0 ? 2 : (code & 0xf8) == 0xf0 ? 3 : -1;

	if (more > 0)
		code &= 0x3fU >> more;
	for (; more > 0 && (*s & 0xc0) == 0x80; more--)
		code = code << 6 | (*s++ & 0x3f);
	*text = (const char *)s;
	return more == 0 ? code : 0xfffd;
}

static const struct glyph *
find_glyph(enum font font, uint32_t code)
{
	size_t low = 0, high = fonts[font].count;

	while (low < high) {
		const size_t middle = (low + high) / 2;
		const struct glyph *g = &fonts[font].glyphs[middle];

		if (g->code == code)
			return g;
		if (g->code < code)
			low = middle + 1;
		else
			high = middle;
	}
	return code == '?' ? &fonts[font].glyphs[0] : find_glyph(font, '?');
}

/* A letter comes from one of two places. */
struct letter {
	const struct glyph *glyph;
	const struct han *han;	/* or NULL */
	const uint8_t *square;
	int y;			/* of the square, below the top of the line */
	int advance;
};

static const uint8_t *
find_square(const struct han *h, uint32_t code)
{
	size_t low = 0, high = h->count;

	while (low < high) {
		const size_t middle = (low + high) / 2;
		const uint32_t at = h->data[2 * middle] |
		    (uint32_t)h->data[2 * middle + 1] << 8;

		if (at == code)
			return h->data + 2 * h->count + middle *
			    (((size_t)h->size * h->height + 3) / 4);
		if (at < code)
			low = middle + 1;
		else
			high = middle;
	}
	return NULL;
}

static struct letter
find_letter(enum font font, uint32_t code)
{
	struct letter l = { .glyph = NULL };

	/* Only the small font has all Chinese letters. */
	for (int i = (int)font; code >= HAN && i >= 0; i--) {
		const struct han *h = &hans[i];

		l.square = find_square(h, code);
		if (l.square == NULL)
			continue;
		l.han = h;
		l.y = h->top + (fonts[font].height - fonts[i].height) / 2;
		l.advance = h->size;
		return l;
	}
	l.glyph = find_glyph(font, code);
	l.advance = l.glyph->advance;
	return l;
}

static unsigned int
square_alpha(const struct letter *l, int x, int y)
{
	const int at = y * l->han->size + x;

	return (l->square[at / 4] >> (6 - 2 * (at % 4)) & 3) * 21U;
}

int
panel_text_width(enum font font, const char *text)
{
	int width = 0;

	while (*text != '\0')
		width += find_letter(font, next_code(&text)).advance;
	return width;
}

/* A line does not start with these, and does not end with the others. */
static int
is_one_of(uint32_t code, const char *set)
{
	while (*set != '\0')
		if (next_code(&set) == code)
			return 1;
	return 0;
}

size_t
panel_line(enum font font, const char *text, int limit)
{
	const char *at = text;
	uint32_t before = 0;
	size_t best = 0;
	int width = 0;

	while (*at != '\0') {
		const char *next = at;
		const uint32_t code = next_code(&next);

		if (before == ' ' || ((code >= HAN || before >= HAN) &&
		    code != ' ' && !is_one_of(code, "，。、；：？！）》」』”’…%,.;:?!)") &&
		    !is_one_of(before, "（《「『“‘(")))
			best = (size_t)(at - text);
		width += find_letter(font, code).advance;
		if (width > limit && code != ' ')
			return best != 0 ? best : at != text ?
			    (size_t)(at - text) : (size_t)(next - text);
		before = code;
		at = next;
	}
	return (size_t)(at - text);
}

static void
stamp_letter(enum font font, const struct letter *l, int x, int y,
    uint16_t color)
{
	int height, skip;

	if (l->han == NULL) {
		stamp(fonts[font].node, l->glyph->x, l->glyph->y,
		    l->glyph->width, fonts[font].height, x + l->glyph->left, y,
		    color);
		return;
	}
	y += l->y;
	height = l->han->height;
	if (x < 0 || x + l->han->size > SIZE || !rows(&y, &height, &skip))
		return;
	for (int j = 0; j < height; j++)
		for (int i = 0; i < l->han->size; i++) {
			const unsigned int alpha = square_alpha(l, i, skip + j);
			uint16_t *p = pixels + (y + j) * SIZE + x + i;

			if (alpha != 0)
				*p = alpha == 63 ? color :
				    panel_blend(*p, color, alpha);
		}
}

int
panel_text(enum font font, int x, int y, int limit, const char *text,
    uint16_t color)
{
	const int cut = panel_text_width(font, text) > limit;
	const struct letter dots = find_letter(font, 0x2026);
	const int end = x + limit - (cut ? dots.advance : 0);

	while (*text != '\0') {
		const struct letter l = find_letter(font, next_code(&text));

		if (cut && x + l.advance > end) {
			stamp_letter(font, &dots, x, y, color);
			return x + dots.advance;
		}
		stamp_letter(font, &l, x, y, color);
		x += l.advance;
	}
	return x;
}

void
panel_label(uint16_t *out, int width, int height, int x, int y,
    const char *text, uint16_t color)
{
	const struct eqml_bitmap *mask =
	    eqml_kit.program->nodes[fonts[SMALL].node].bitmap;
	uint16_t line[64];

	while (*text != '\0') {
		const struct letter l = find_letter(SMALL, next_code(&text));
		const struct glyph *g = l.glyph;
		int left = x;

		x += l.advance;
		if (l.han != NULL) {
			for (int j = 0; j < l.han->height; j++)
				for (int i = 0; i < l.han->size; i++) {
					const int row = y + l.y + j;
					uint16_t *p = out + row * width + left + i;

					if (row >= 0 && row < height &&
					    left + i >= 0 && left + i < width)
						*p = panel_blend(*p, color,
						    square_alpha(&l, i, j));
				}
			continue;
		}
		left += g->left;
		if (left < 0 || left + g->width > width || g->width > 64)
			continue;
		for (int j = 0; j < fonts[SMALL].height; j++) {
			if (y + j < 0 || y + j >= height)
				continue;
			eqml_bitmap_read(mask, (uint16_t)(g->y + j), g->x,
			    g->width, line);
			for (int i = 0; i < g->width; i++) {
				uint16_t *p = out + (y + j) * width + left + i;

				*p = panel_blend(*p, color, line[i] >> 5 & 63);
			}
		}
	}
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
