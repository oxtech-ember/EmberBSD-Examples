/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SHOWCASE_CAMERA_PICTURE_H
#define MOSAICO_SHOWCASE_CAMERA_PICTURE_H

#include <stdint.h>

#define CAMERA_WIDTH 640
#define CAMERA_HEIGHT 480
#define CAMERA_BYTES (CAMERA_WIDTH * CAMERA_HEIGHT * 2)
/* A square from the middle of the camera frame, at three fifths of its size. */
#define PICTURE_WIDTH 288
#define PICTURE_HEIGHT 288

/* Reduce a UYVY frame with the BT.601 video range to an RGB565 picture. The
 * module is on its side in the case and its picture is mirrored, so also turn
 * the picture to the left and exchange left and right. */
void camera_picture(const uint8_t *uyvy, uint16_t *picture);

#endif
