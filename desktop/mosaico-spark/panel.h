/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_PANEL_H
#define MOSAICO_SPARK_PANEL_H

#include <stdint.h>

#include "eqml_input.h"
#include "kit-data.h"

/* The colors of make-art.py. */
#define RGB(r, g, b) ((uint16_t)((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3))
#define BG RGB(0x14, 0x1b, 0x1d)
#define CARD RGB(0x22, 0x2c, 0x2f)
#define CARD_ON RGB(0x34, 0x42, 0x45)
#define ORANGE RGB(0xff, 0x95, 0x60)
#define CREAM RGB(0xf8, 0xf3, 0xe8)
#define MUTED RGB(0x9a, 0xa8, 0xa6)
#define MINT RGB(0xa8, 0xf0, 0xb8)
#define INK RGB(0x1d, 0x15, 0x12)

enum font { SMALL, BOLD, TITLE_FONT };

/* A page of 480 x 480 pixels that the program draws itself. The memory exists
 * only between panel_open() and panel_close(). */
int panel_open(void);
void panel_close(struct eqml_ui *);
/* Limit the drawing to the rows from top to bottom. */
void panel_clip(int top, int bottom);
void panel_fill(int x, int y, int width, int height, uint16_t color);
void panel_round(int x, int y, int width, int height, int radius,
    uint16_t color);
void panel_icon(enum icon, int x, int y, uint16_t color);
int panel_text_width(enum font, const char *utf8);
/* Return the x after the text. A text wider than the limit ends with dots. */
int panel_text(enum font, int x, int y, int limit, const char *utf8,
    uint16_t color);
/* Draw a small text with its new lines, and more where the width needs them. The
 * lines are step rows apart. A text of more lines than the limit, which can be
 * 0, ends with dots. Return the row after it. */
int panel_lines(int x, int y, int width, int step, unsigned int limit,
    enum eqml_align, const char *utf8, uint16_t color);
/* Mix a color with the one below it. The alpha is from 0 to 63. */
uint16_t panel_blend(uint16_t below, uint16_t color, unsigned int alpha);
/* Draw a small text in a picture of the caller. The page can be closed. */
void panel_label(uint16_t *pixels, int width, int height, int x, int y,
    const char *utf8, uint16_t color);
void panel_sign(uint16_t *pixels, int width, int x, int y, enum icon,
    uint16_t color);
/* Hide the rows above this one, which is at a multiple of 40. */
int panel_from(struct eqml_ui *, int top);
/* Put the changed rows on the screen. Return -1 after an error. */
int panel_show(struct eqml_ui *);

#endif
