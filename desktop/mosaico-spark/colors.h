/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_COLORS_H
#define MOSAICO_SPARK_COLORS_H

/* The colors of Spark.qml.in, for the objects that the program colors. */
#define RGB(r, g, b) ((uint16_t)((r) >> 3 << 11 | (g) >> 2 << 5 | (b) >> 3))
#define BG RGB(0x14, 0x1b, 0x1d)
#define ORANGE RGB(0xff, 0x95, 0x60)
#define CREAM RGB(0xf8, 0xf3, 0xe8)
#define MUTED RGB(0x9a, 0xa8, 0xa6)
#define MINT RGB(0xa8, 0xf0, 0xb8)
#define SKY RGB(0x8c, 0xc4, 0xff)
#define INK RGB(0x1d, 0x15, 0x12)

#endif
