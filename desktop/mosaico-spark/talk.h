/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_TALK_H
#define MOSAICO_SPARK_TALK_H

#include <poll.h>
#include <stdint.h>

#include "eqml_input.h"

/* A question to the real Spark: the recording, its program and its answer.
 * The program is agent-lua with companion.lua of EmberBSD-Spark. */

/* MOOD_WAITS: the speech stops, because its sound comes too slowly. */
enum mood { MOOD_LISTENS, MOOD_THINKS, MOOD_SPEAKS, MOOD_WAITS, MOOD_HAPPY,
	MOOD_SAD, MOOD_CALM };

/* Report whether the program, its configuration and a key are there. */
int talk_ready(void);
/* The name of the model and its server, for the user. */
void talk_model(char *, size_t);
void talk_server(char *, size_t);
/* The file for a picture of the camera. It exists until the end of the page. */
const char *talk_new_photo(void);
void talk_drop_photo(void);
/* Begin a question, with the picture if photo is not zero. */
void talk_open(int photo, int microphone);
void talk_close(struct eqml_ui *);
/* A signal of the scene. Return 1 if it is for the conversation. */
int talk_signal(struct eqml_ui *, const char *name, uint64_t now);
/* Return 1 when the user leaves the page. */
int talk_left(void);
/* The orange button: send the question or ask the next one. */
void talk_press(uint64_t now);
int talk_wait(struct pollfd *, uint64_t now);
/* Return 1 after a change and -1 after an error. */
int talk_work(struct eqml_ui *, const struct pollfd *, uint64_t now);
enum mood talk_mood(void);
/* Before the program ends: stop the child and remove the recording. */
void talk_stop(void);

#endif
