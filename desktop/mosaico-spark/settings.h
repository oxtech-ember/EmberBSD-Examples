/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_SETTINGS_H
#define MOSAICO_SPARK_SETTINGS_H

#include <stdint.h>

#include "eqml_input.h"
#include "slots.h"

/* The settings file has these numbers, so add new languages at the end. */
enum language { LANGUAGE_RU, LANGUAGE_EN, LANGUAGE_COUNT };

/* The choices of the user. They stay in SETTINGS_FILE. */
struct settings {
	int camera, microphone, ask_outside;
	int aloud, volume, humor;
	int language;		/* one of enum language */
	int button;		/* the orange one: 0 a question, 1 a picture */
	int slots[2];		/* what the user connected, from slots.h */
	int brightness, sleep;	/* percent, and an index of the times */
};
extern struct settings settings;

void settings_load(void);
/* The code of the language, as in the names of the files in i18n/. */
const char *settings_language(void);
/* Spark changes a setting by its name: "brightness" or "volume", in percent.
 * Return -1 if there is no such setting. */
int settings_change(const char *name, int value);
/* Remember what is in a slot, or PORT_NONE. */
void settings_attach(enum side, int port);
/* Milliseconds without a touch before the screen goes dark, or 0. */
uint64_t settings_sleep_ms(void);
/* SETTINGS_LEFT and SETTINGS_RIGHT open the page of the interface in this slot,
 * or the list for a free one. */
enum settings_page { SETTINGS_MENU, SETTINGS_MIND, SETTINGS_LEFT,
	SETTINGS_RIGHT };
int settings_open(enum settings_page, uint64_t now);
void settings_close(struct eqml_ui *);
/* Return 1 when the user leaves the settings. */
int settings_pointer(enum eqml_phase, int x, int y, uint64_t now);
int settings_wait(uint64_t now);
/* Draw after a change. Return 1 for a new picture and -1 after an error. */
int settings_work(struct eqml_ui *, uint64_t now);

#endif
