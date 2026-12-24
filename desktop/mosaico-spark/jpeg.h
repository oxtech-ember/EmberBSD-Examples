/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_JPEG_H
#define MOSAICO_SPARK_JPEG_H

#include <stdint.h>
#include <stdio.h>

#define JPEG_SIZE 480

/* Write the square that camera_picture() shows, at the full size of the
 * camera: the middle of a 640 x 480 UYVY frame, turned to the left and with
 * left and right exchanged. Return -1 after an error of the file. */
int jpeg_write(FILE *, const uint8_t *uyvy);

#endif
