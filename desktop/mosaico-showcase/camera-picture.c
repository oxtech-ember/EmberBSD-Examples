/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include "camera-picture.h"

static inline uint16_t
pixel(int32_t luma, int32_t red, int32_t green, int32_t blue)
{
	/* The values have 8 fraction bits; the luma scale is 298 / 256. */
	int32_t r = luma + red, g = luma + green, b = luma + blue;

	r = r < 0 ? 0 : r > 65535 ? 65535 : r;
	g = g < 0 ? 0 : g > 65535 ? 65535 : g;
	b = b < 0 ? 0 : b > 65535 ? 65535 : b;
	return (uint16_t)((r & 0xf800) | (g >> 5 & 0x07e0) | b >> 11);
}

/* Five pairs of pixels give six pixels: the outer two of each five are
 * averages of two, and the middle one is a copy. A camera row becomes a column
 * of the picture, from the bottom to the top. The first row is the last
 * column. */
static void
picture_row(const uint8_t *in, uint16_t *picture)
{
	/* For each result: two luma bytes, and the pair with its color. */
	static const uint8_t from[6][3] = {
		{ 1, 3, 0 }, { 5, 5, 4 }, { 7, 9, 8 },
		{ 11, 13, 12 }, { 15, 15, 12 }, { 17, 19, 16 }
	};
	const unsigned int at = (PICTURE_HEIGHT - 1) * PICTURE_WIDTH;
	unsigned int x, i;

	for (x = 0; x < PICTURE_HEIGHT; x += 6, in += 20) {
		int32_t red = 0, green = 0, blue = 0;
		unsigned int last = 255;

		for (i = 0; i < 6; i++) {
			const unsigned int color = from[i][2];
			const int32_t luma = 149 *
			    ((int32_t)in[from[i][0]] + in[from[i][1]] - 32) + 128;

			if (color != last) {
				const int32_t u = (int32_t)in[color] - 128;
				const int32_t v = (int32_t)in[color + 2] - 128;

				red = 409 * v;
				green = -100 * u - 208 * v;
				blue = 516 * u;
				last = color;
			}
			picture[at - (x + i) * PICTURE_WIDTH] =
			    pixel(luma, red, green, blue);
		}
	}
}

void
camera_picture(const uint8_t *uyvy, uint16_t *picture)
{
	static const uint8_t rows[3] = { 0, 2, 4 };
	/* The camera pixels before the square, in full groups of five pairs. */
	const unsigned int skip = (CAMERA_WIDTH - PICTURE_HEIGHT * 5 / 3) / 2;
	unsigned int x;

	for (x = 0; x < PICTURE_WIDTH; x++)
		picture_row(uyvy + ((x / 3 * 5 + rows[x % 3]) * CAMERA_WIDTH +
		    skip) * 2, picture + PICTURE_WIDTH - 1 - x);
}
