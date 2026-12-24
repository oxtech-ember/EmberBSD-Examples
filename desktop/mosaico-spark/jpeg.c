/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * A small baseline JPEG encoder (ITU-T T.81) for one picture size. It reads
 * the camera frame in place and needs no memory for a second picture. The
 * chroma planes have half of the size in both directions.
 */

#include <string.h>

#include "camera-picture.h"
#include "jpeg.h"

/* cos((2x + 1) u pi / 16) / 2, and the first row by sqrt(1/2), in 1/8192. */
static const int16_t cosine[8][8] = {
	{ 2896, 2896, 2896, 2896, 2896, 2896, 2896, 2896 },
	{ 4017, 3406, 2276, 799, -799, -2276, -3406, -4017 },
	{ 3784, 1567, -1567, -3784, -3784, -1567, 1567, 3784 },
	{ 3406, -799, -4017, -2276, 2276, 4017, 799, -3406 },
	{ 2896, -2896, -2896, 2896, 2896, -2896, -2896, 2896 },
	{ 2276, -4017, 799, 3406, -3406, -799, 4017, -2276 },
	{ 1567, -3784, 3784, -1567, -1567, 3784, -3784, 1567 },
	{ 799, -2276, 3406, -4017, 4017, -3406, 2276, -799 },
};
static const uint8_t zigzag[64] = {
	0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
	12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
	35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
	58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};
/* Annex K.1 of the standard at quality 80, in rows. */
static const uint8_t quantum[2][64] = {
	{
	    6, 4, 4, 6, 10, 16, 20, 24,
	    5, 5, 6, 8, 10, 23, 24, 22,
	    6, 5, 6, 10, 16, 23, 28, 22,
	    6, 7, 9, 12, 20, 35, 32, 25,
	    7, 9, 15, 22, 27, 44, 41, 31,
	    10, 14, 22, 26, 32, 42, 45, 37,
	    20, 26, 31, 35, 41, 48, 48, 40,
	    29, 37, 38, 39, 45, 40, 41, 40
	},
	{
	    7, 7, 10, 19, 40, 40, 40, 40,
	    7, 8, 10, 26, 40, 40, 40, 40,
	    10, 10, 22, 40, 40, 40, 40, 40,
	    19, 26, 40, 40, 40, 40, 40, 40,
	    40, 40, 40, 40, 40, 40, 40, 40,
	    40, 40, 40, 40, 40, 40, 40, 40,
	    40, 40, 40, 40, 40, 40, 40, 40,
	    40, 40, 40, 40, 40, 40, 40, 40
	},
};
/* Annex K.3: how many codes have each length, and their values. */
static const uint8_t dc_count[2][16] = {
	{ 0, 1, 5, 1, 1, 1, 1, 1, 1 }, { 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1 }
};
static const uint8_t ac_count[2][16] = {
	{ 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d },
	{ 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77 }
};
static const uint8_t ac_value[2][162] = {
	{
	    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06,
	    0x13, 0x51, 0x61, 0x07, 0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08,
	    0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0, 0x24, 0x33, 0x62, 0x72,
	    0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
	    0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45,
	    0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59,
	    0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74, 0x75,
	    0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
	    0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3,
	    0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6,
	    0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9,
	    0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
	    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4,
	    0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa
	},
	{
	    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41,
	    0x51, 0x07, 0x61, 0x71, 0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91,
	    0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0, 0x15, 0x62, 0x72, 0xd1,
	    0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
	    0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44,
	    0x45, 0x46, 0x47, 0x48, 0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58,
	    0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69, 0x6a, 0x73, 0x74,
	    0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
	    0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a,
	    0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4,
	    0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5, 0xc6, 0xc7,
	    0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
	    0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4,
	    0xf5, 0xf6, 0xf7, 0xf8, 0xf9, 0xfa
	},
};

struct code {
	uint16_t bits;
	uint8_t length;
};

static struct {
	FILE *file;
	uint32_t bits;
	int count;
	struct code dc[2][12], ac[2][256];
} out;

static void
make_codes(const uint8_t count[16], const uint8_t *value, struct code *codes)
{
	uint16_t next = 0;

	for (int length = 1; length <= 16; length++, next = (uint16_t)(next << 1))
		for (int i = 0; i < count[length - 1]; i++)
			codes[*value++] = (struct code){ next++, (uint8_t)length };
}

static void
put_bits(uint32_t bits, int count)
{
	out.bits = out.bits << count | bits;
	out.count += count;
	while (out.count >= 8) {
		const int byte = out.bits >> (out.count - 8) & 0xff;

		(void)putc(byte, out.file);
		/* A zero after 0xff says that it is not a marker. */
		if (byte == 0xff)
			(void)putc(0, out.file);
		out.count -= 8;
	}
	out.bits &= (1U << out.count) - 1;
}

/* A value goes out as its number of bits and then these bits. */
static int
size_of(int value)
{
	int size = 0;

	for (value = value < 0 ? -value : value; value != 0; value >>= 1)
		size++;
	return size;
}

static void
put_value(int value, int size)
{
	put_bits((uint32_t)(value < 0 ? value - 1 : value) & ((1U << size) - 1),
	    size);
}

static void
put_code(const struct code *code)
{
	put_bits(code->bits, code->length);
}

static void
put_block(const int16_t in[64], int chroma, int *last)
{
	int32_t half[64];
	int zeros = 0;

	for (int y = 0; y < 8; y++)
		for (int u = 0; u < 8; u++) {
			int32_t sum = 0;

			for (int x = 0; x < 8; x++)
				sum += cosine[u][x] * in[y * 8 + x];
			half[y * 8 + u] = (sum + 512) >> 10;
		}
	for (int i = 0; i < 64; i++) {
		const int u = zigzag[i] & 7, v = zigzag[i] >> 3;
		const int32_t step = quantum[chroma][zigzag[i]];
		int32_t sum = 0;
		int value, size;

		for (int y = 0; y < 8; y++)
			sum += cosine[v][y] * half[y * 8 + u];
		sum = (sum + 32768) >> 16;
		value = (int)((sum < 0 ? sum - step / 2 : sum + step / 2) / step);
		if (i == 0) {
			size = size_of(value - *last);
			put_code(&out.dc[chroma][size]);
			put_value(value - *last, size);
			*last = value;
			continue;
		}
		if (value == 0) {
			zeros++;
			continue;
		}
		for (; zeros > 15; zeros -= 16)
			put_code(&out.ac[chroma][0xf0]);
		size = size_of(value);
		put_code(&out.ac[chroma][zeros << 4 | size]);
		put_value(value, size);
		zeros = 0;
	}
	if (zeros != 0)
		put_code(&out.ac[chroma][0]);
}

static void
put_marker(int marker, int length)
{
	(void)putc(0xff, out.file);
	(void)putc(marker, out.file);
	(void)putc(length >> 8, out.file);
	(void)putc(length & 0xff, out.file);
}

static void
put_header(void)
{
	static const uint8_t start[] = { 0xff, 0xd8 };
	static const uint8_t frame[] = { 8, JPEG_SIZE >> 8, JPEG_SIZE & 0xff,
		JPEG_SIZE >> 8, JPEG_SIZE & 0xff, 3, 1, 0x22, 0, 2, 0x11, 1,
		3, 0x11, 1 };
	static const uint8_t scan[] = { 3, 1, 0, 2, 0x11, 3, 0x11, 0, 63, 0 };
	static const uint8_t jfif[] = { 'J', 'F', 'I', 'F', 0, 1, 1, 0, 0, 1,
		0, 1, 0, 0 };

	(void)fwrite(start, 1, sizeof(start), out.file);
	put_marker(0xe0, 2 + (int)sizeof(jfif));
	(void)fwrite(jfif, 1, sizeof(jfif), out.file);
	for (int t = 0; t < 2; t++) {
		put_marker(0xdb, 2 + 1 + 64);
		(void)putc(t, out.file);
		for (int i = 0; i < 64; i++)
			(void)putc(quantum[t][zigzag[i]], out.file);
	}
	put_marker(0xc0, 2 + (int)sizeof(frame));
	(void)fwrite(frame, 1, sizeof(frame), out.file);
	for (int t = 0; t < 2; t++) {
		put_marker(0xc4, 2 + 1 + 16 + 12);
		(void)putc(t, out.file);
		(void)fwrite(dc_count[t], 1, 16, out.file);
		for (int i = 0; i < 12; i++)
			(void)putc(i, out.file);
		put_marker(0xc4, 2 + 1 + 16 + 162);
		(void)putc(0x10 | t, out.file);
		(void)fwrite(ac_count[t], 1, 16, out.file);
		(void)fwrite(ac_value[t], 1, 162, out.file);
	}
	put_marker(0xda, 2 + (int)sizeof(scan));
	(void)fwrite(scan, 1, sizeof(scan), out.file);
}

/* Read 8 x 8 samples from the picture place x, y. The camera gives luma from
 * 16 to 235 and chroma from 16 to 240; JPEG uses the full range. */
static void
get_block(const uint8_t *uyvy, int component, int x, int y, int16_t block[64])
{
	const int step = component == 0 ? 1 : 2;
	const int scale = component == 0 ? 298 : 291;

	for (int j = 0; j < 8; j++)
		for (int i = 0; i < 8; i++) {
			const int column = CAMERA_WIDTH - 1 -
			    (CAMERA_WIDTH - JPEG_SIZE) / 2 - (y + j * step);
			const int row = JPEG_SIZE - 1 - (x + i * step);
			const uint8_t *pair = uyvy + (row * CAMERA_WIDTH +
			    (column & ~1)) * 2;
			int value = component == 0 ?
			    (pair[1 + (column & 1) * 2] - 16) * scale / 256 - 128 :
			    (pair[component == 1 ? 0 : 2] - 128) * scale / 256;

			value = value < -128 ? -128 : value > 127 ? 127 : value;
			block[j * 8 + i] = (int16_t)value;
		}
}

int
jpeg_write(FILE *file, const uint8_t *uyvy)
{
	static const uint8_t dc_value[12] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10,
		11 };
	int last[3] = { 0, 0, 0 };
	int16_t block[64];

	out.file = file;
	out.bits = 0;
	out.count = 0;
	for (int t = 0; t < 2; t++) {
		make_codes(dc_count[t], dc_value, out.dc[t]);
		make_codes(ac_count[t], ac_value[t], out.ac[t]);
	}
	put_header();
	for (int y = 0; y < JPEG_SIZE; y += 16)
		for (int x = 0; x < JPEG_SIZE; x += 16) {
			for (int i = 0; i < 4; i++) {
				get_block(uyvy, 0, x + (i & 1) * 8,
				    y + (i >> 1) * 8, block);
				put_block(block, 0, &last[0]);
			}
			for (int c = 1; c < 3; c++) {
				get_block(uyvy, c, x, y, block);
				put_block(block, 1, &last[c]);
			}
		}
	/* Fill the last byte with ones. */
	if (out.count != 0)
		put_bits((1U << (8 - out.count)) - 1, 8 - out.count);
	(void)putc(0xff, file);
	(void)putc(0xd9, file);
	return ferror(file) ? -1 : 0;
}
