/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_SAY_H
#define MOSAICO_SPARK_SAY_H

/* The program "ui --say RATE" is the player of companion.lua. It reads base64
 * of linear 16-bit samples from stdin, one string in each line, and plays them
 * on the speaker. A line with a dot is the end: the program then waits until
 * the last sound is over. */
int say_main(const char *rate);

#endif
