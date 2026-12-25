/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * The settings of Spark. Each page is one function that draws the page and
 * adds its touch areas. After a change the page is drawn again.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "device.h"
#include "mosaico-spark-ts.h"
#include "translate.h"
#include "panel.h"
#include "settings.h"
#include "talk.h"
#include "wifi.h"

#ifndef SETTINGS_FILE
#define SETTINGS_FILE "/var/db/spark-ui.conf"
#endif
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define LEFT 28
#define WIDE 424
#define HEAD 84			/* rows above the list */
#define END 480
#define NEVER UINT64_MAX
#define SLIP 24			/* a finger moves so much in a touch: 2 mm */

enum page { MENU, WIFI, PASSWORD, JOIN, VOICE, SENSES, BUTTON, MIND, LANGUAGE,
	SCREEN, DEVICE, SLOT, PORT };
enum action { NONE, BACK, OPEN, NETWORK, KEY, SHIFT, SYMBOLS, ERASE, SPACE,
	REVEAL, ENTER, TOGGLE, SLIDE, CHOOSE, REMEMBER, AGAIN, RESTART, CONNECT, ATTACH,
	NOTHING };

struct zone {
	int x, y, width, height;
	enum action action;
	int value;
	int *target;
};

struct settings settings = { .camera = 1, .microphone = 1, .ask_outside = 1,
    .aloud = 1, .volume = 67, .humor = 40, .brightness = 100, .sleep = 2,
    .slots = { PORT_CAMERA, PORT_NONE } };
static const struct {
	const char *name;
	int *value;
	int limit;
} saved[] = {
	{ "camera", &settings.camera, 1 },
	{ "microphone", &settings.microphone, 1 },
	{ "ask-outside", &settings.ask_outside, 1 },
	{ "aloud", &settings.aloud, 1 }, { "volume", &settings.volume, 100 },
	{ "humor", &settings.humor, 100 },
	{ "button", &settings.button, 1 },
	{ "left", &settings.slots[SIDE_LEFT], PORT_LAST },
	{ "right", &settings.slots[SIDE_RIGHT], PORT_LAST },
	{ "brightness", &settings.brightness, 100 },
	{ "sleep", &settings.sleep, 3 },
	{ "language", &settings.language, LANGUAGE_COUNT - 1 }
};
/* Each name is in its own language, so that everyone finds it. */
static const struct {
	const char *code, *name;
} languages[LANGUAGE_COUNT] = {
	[LANGUAGE_RU] = { "ru", "Русский" }, [LANGUAGE_EN] = { "en", "English" }
};
static const uint64_t sleep_ms[] = { 60000, 300000, 900000, 0 };

static struct {
	enum page page;
	struct zone zones[64];
	size_t zone_count;
	int pressed;		/* a zone, or -1 */
	/* A redraw can move the zones under the finger, so keep these. */
	struct zone down;
	struct wifi_network down_network;
	int touched, down_y, last_y, moved, drawing;
	int scroll, height;	/* of the list */
	int speed;		/* of the list, in 1/16 pixels per step */
	uint64_t moved_at, glide_at, redraw_at, restart_at;
	struct wifi_network network;
	char password[WIFI_PASSWORD + 1];
	int shift, symbols, reveal;
	struct power power;
	int no_brightness, remembered, ready;
	enum side side;		/* of the pages about a connector */
	int port;
	enum module module;
	char module_name[33];
	int leave;
} s = { .pressed = -1, .glide_at = NEVER, .redraw_at = NEVER,
    .restart_at = NEVER };

const char *
settings_language(void)
{
	return languages[settings.language].code;
}

static void
use_language(void)
{
	/* The texts in the program are English, so that this has no file. */
	(void)eqml_set_language(&eqml_spark_translations,
	    settings.language == LANGUAGE_EN ? NULL : settings_language());
}

void
settings_load(void)
{
	char name[32];
	int value, volume = 0;
	FILE *f = fopen(SETTINGS_FILE, "r");

	if (f != NULL) {
		while (fscanf(f, "%31s %d", name, &value) == 2)
			for (size_t i = 0; i < COUNT(saved); i++)
				if (strcmp(name, saved[i].name) == 0 &&
				    value >= 0 && value <= saved[i].limit)
					*saved[i].value = value;
		volume = 1;
		(void)fclose(f);
	}
	use_language();
	/* A dark screen would hide the way to make it light. */
	if (settings.brightness < 10)
		settings.brightness = 10;
	s.no_brightness = device_brightness(settings.brightness) == -1;
	/* The mixer has a value of its own until the user selects one. */
	if (volume)
		(void)device_volume(settings.volume);
}

static void
save(void)
{
	FILE *f = fopen(SETTINGS_FILE ".new", "w");
	int error;

	if (f == NULL)
		return;
	for (size_t i = 0; i < COUNT(saved); i++)
		(void)fprintf(f, "%s %d\n", saved[i].name, *saved[i].value);
	error = ferror(f);
	if (fclose(f) != 0 || error)
		(void)remove(SETTINGS_FILE ".new");
	else
		(void)rename(SETTINGS_FILE ".new", SETTINGS_FILE);
}

int
settings_change(const char *name, int value)
{
	int *target = strcmp(name, "volume") == 0 ? &settings.volume :
	    strcmp(name, "brightness") == 0 && !s.no_brightness ?
	    &settings.brightness : NULL;
	int error;

	if (target == NULL || value < (target == &settings.volume ? 0 : 10) ||
	    value > 100)
		return -1;
	error = target == &settings.volume ? device_volume(value) :
	    device_brightness(value);
	if (error == -1)
		return -1;
	*target = value;
	save();
	return 0;
}

void
settings_attach(enum side side, int port)
{
	settings.slots[side] = port;
	save();
}

uint64_t
settings_sleep_ms(void)
{
	return s.no_brightness ? 0 : sleep_ms[settings.sleep];
}

/* Add a touch area. Return nonzero while a finger is on it. */
static int
zone(int x, int y, int width, int height, enum action action, int value,
    int *target)
{
	const size_t i = s.zone_count;

	if (i == COUNT(s.zones))
		return 0;
	s.zones[s.zone_count++] = (struct zone){ x, y, width, height, action,
	    value, target };
	return s.pressed == (int)i && !s.moved;
}

static void
head(enum font font, const char *title)
{
	panel_clip(0, HEAD);
	panel_fill(0, 0, 480, HEAD, BG);
	if (zone(0, 0, 84, HEAD, BACK, 0, NULL))
		panel_round(16, 14, 56, 56, 18, CARD_ON);
	panel_icon(ICON_BACK, 30, 28, CREAM);
	/* The large font has only the letters of the titles. */
	panel_text(font, 92, font == BOLD ? 31 : 28, 360, title, CREAM);
}

/* A page with a list starts and ends with these. */
static int
begin(const char *title)
{
	head(TITLE_FONT, title);
	panel_clip(HEAD, END);
	panel_fill(0, HEAD, 480, END - HEAD, BG);
	return HEAD + 4 - s.scroll;
}

static void
end(int y)
{
	s.height = y + s.scroll - HEAD + 12;
	/* The scroll bar shows that there is more. */
	if (s.height > END - HEAD) {
		const int all = END - HEAD - 16;
		const int size = all * (END - HEAD) / s.height;

		panel_round(468, HEAD + 8 + (all - size) * s.scroll /
		    (s.height - (END - HEAD)), 4, size, 2, CARD_ON);
	}
}

static void
note(int *y, const char *text)
{
	char line[160];

	while (*text != '\0') {
		const size_t length = strcspn(text, "\n");

		(void)snprintf(line, sizeof(line), "%.*s", (int)length, text);
		panel_text(SMALL, LEFT, *y, WIDE, line, MUTED);
		*y += 26;
		text += length + (text[length] == '\n');
	}
	*y += 8;
}

static void
middle(int *y, const char *text)
{
	char line[160];

	while (*text != '\0') {
		const size_t length = strcspn(text, "\n");

		(void)snprintf(line, sizeof(line), "%.*s", (int)length, text);
		panel_text(SMALL, 240 - panel_text_width(SMALL, line) / 2, *y,
		    WIDE, line, MUTED);
		*y += 28;
		text += length + (text[length] == '\n');
	}
}

static void
menu_row(int *y, enum icon icon, const char *title, const char *value,
    enum page page)
{
	const int on = zone(LEFT, *y - 5, WIDE, 86, OPEN, page, NULL);

	panel_round(LEFT, *y, WIDE, 76, 18, on ? CARD_ON : CARD);
	panel_icon(icon, 46, *y + 24, ORANGE);
	panel_text(BOLD, 92, *y + 14, 310, title, CREAM);
	panel_text(SMALL, 92, *y + 42, 310, value, MUTED);
	panel_icon(ICON_NEXT, 412, *y + 24, MUTED);
	*y += 86;
}

static void
toggle(int *y, const char *title, const char *value, int *target)
{
	const int on = *target;

	(void)zone(LEFT, *y - 5, WIDE, 86, TOGGLE, 0, target);
	panel_round(LEFT, *y, WIDE, 76, 18, CARD);
	panel_text(BOLD, 48, *y + 14, 310, title, CREAM);
	panel_text(SMALL, 48, *y + 42, 310, value, MUTED);
	panel_round(376, *y + 22, 58, 32, 16, on ? MINT : CARD_ON);
	panel_round(on ? 405 : 379, *y + 25, 26, 26, 13, on ? INK : MUTED);
	*y += 86;
}

static void
slider(int *y, const char *title, int *target, int least)
{
	const int length = 384, value = *target;
	char text[8];

	/* The area starts at the scale, so that a touch gives the value. */
	(void)zone(48, *y + 40, length, 50, SLIDE, least, target);
	panel_round(LEFT, *y, WIDE, 94, 18, CARD);
	panel_text(BOLD, 48, *y + 14, 290, title, CREAM);
	(void)snprintf(text, sizeof(text), "%d %%", value);
	panel_text(BOLD, 432 - panel_text_width(BOLD, text), *y + 14, 80, text,
	    MUTED);
	panel_round(48, *y + 60, length, 8, 4, CARD_ON);
	if (value * length / 100 >= 8)
		panel_round(48, *y + 60, value * length / 100, 8, 4, ORANGE);
	panel_round(48 + value * (length - 28) / 100, *y + 50, 28, 28, 14,
	    CREAM);
	*y += 104;
}

/* One of several answers to a question. */
static void
choice(int *y, const char *title, const char *const *names, int count,
    int *target)
{
	const int width = 384 / count;

	panel_round(LEFT, *y, WIDE, 98, 18, CARD);
	panel_text(BOLD, 48, *y + 14, 384, title, CREAM);
	panel_round(48, *y + 46, 384, 40, 14, BG);
	for (int i = 0; i < count; i++) {
		const int x = 48 + i * width;

		(void)zone(x, *y + 40, width, 54, CHOOSE, i, target);
		if (*target == i)
			panel_round(x + 3, *y + 49, width - 6, 34, 12, ORANGE);
		panel_text(SMALL, x + (width - panel_text_width(SMALL,
		    names[i])) / 2, *y + 56, width, names[i],
		    *target == i ? INK : MUTED);
	}
	*y += 108;
}

static void
fact(int *y, const char *title, const char *value)
{
	panel_text(SMALL, 48, *y + 6, 180, title, MUTED);
	panel_text(SMALL, 432 - panel_text_width(SMALL, value), *y + 6, 260,
	    value, CREAM);
	panel_fill(48, *y + 38, 384, 1, CARD_ON);
	*y += 44;
}

static void
button(int x, int y, int width, const char *label, enum action action,
    int strong)
{
	const int on = zone(x, y, width, 60, action, 0, NULL);

	panel_round(x, y, width, 60, 18, strong ? (on ? CREAM : ORANGE) :
	    on ? CARD_ON : CARD);
	panel_text(BOLD, x + (width - panel_text_width(BOLD, label)) / 2, y + 17,
	    width, label, strong ? INK : CREAM);
}

static void
draw_menu(void)
{
	static const char *const times[] =
	    { QT_TRANSLATE_NOOP("Settings", "Dark after a minute"),
	    QT_TRANSLATE_NOOP("Settings", "Dark after 5 minutes"),
	    QT_TRANSLATE_NOOP("Settings", "Dark after 15 minutes"),
	    QT_TRANSLATE_NOOP("Settings", "Always on") };
	char text[96];
	int y = begin(translate("Settings", "Settings", "title"));

	menu_row(&y, ICON_WIFI, "Wi-Fi", !wifi.available ?
	    translate("Settings", "The radio does not answer") :
	    wifi.connected ? wifi.name : translate("Settings", "Not connected"),
	    WIFI);
	(void)snprintf(text, sizeof(text),
	    translate("Settings", "Camera %s · microphone %s"),
	    settings.camera ? translate("Settings", "on", "camera") :
	    translate("Settings", "off", "camera"),
	    settings.microphone ? translate("Settings", "on", "microphone") :
	    translate("Settings", "off", "microphone"));
	menu_row(&y, ICON_EYE, translate("Settings", "Eyes and ears", "title"),
	    text, SENSES);
	(void)snprintf(text, sizeof(text), settings.aloud ?
	    translate("Settings", "Answers aloud · humor %d %%") :
	    translate("Settings", "Answers in text · humor %d %%"),
	    settings.humor);
	menu_row(&y, ICON_SPEAKER,
	    translate("Settings", "Voice and character", "title"), text, VOICE);
	menu_row(&y, ICON_BUTTON,
	    translate("Settings", "Orange button", "title"), settings.button ?
	    translate("Settings", "Takes a photo") :
	    translate("Settings", "Listens to a question"), BUTTON);
	talk_model(text, sizeof(text));
	menu_row(&y, ICON_MIND, translate("Settings", "Mind", "title"),
	    !s.ready ? translate("Settings", "It needs a key for the model") :
	    text, MIND);
	menu_row(&y, ICON_GLOBE, translate("Settings", "Language"),
	    languages[settings.language].name, LANGUAGE);
	menu_row(&y, ICON_SUN, translate("Settings", "Screen", "title"),
	    translate("Settings",
	    times[settings.sleep]), SCREEN);
	if (s.power.percent >= 0)
		(void)snprintf(text, sizeof(text),
		    translate("Settings", "Battery %d %%%s"),
		    s.power.percent, s.power.milliamps > 0 ?
		    translate("Settings", ", charging") : "");
	menu_row(&y, ICON_BATTERY, translate("Settings", "Device", "title"),
	    s.power.percent >= 0 ? text :
	    translate("Settings", "Version and battery"), DEVICE);
	end(y);
}

static uint16_t
signal_color(int signal)
{
	return signal > -67 ? MINT : signal > -78 ? CREAM : MUTED;
}

static void
draw_wifi(void)
{
	char name[33];
	int y = begin(translate("Settings", "Wi-Fi", "title"));

	if (wifi.connected) {
		panel_round(LEFT, y, WIDE, 76, 18, CARD);
		panel_icon(ICON_CHECK, 46, y + 24, MINT);
		panel_text(BOLD, 92, y + 14, 340, wifi.name, CREAM);
		panel_text(SMALL, 92, y + 42, 340, wifi.address[0] != '\0' ?
		    wifi.address :
		    translate("Settings", "Waiting for an address"), MUTED);
		y += 90;
	}
	panel_text(SMALL, LEFT, y + 4, WIDE, !wifi.available ?
	    translate("Settings", "wpa_supplicant does not answer") :
	    wifi.scanning ? translate("Settings", "Looking for networks…") :
	    wifi.count == 0 ? translate("Settings", "No networks here") :
	    translate("Settings", "Near you"), MUTED);
	if (!wifi.scanning && zone(320, y - 10, 160, 48, AGAIN, 0, NULL))
		panel_round(330, y - 6, 130, 36, 14, CARD_ON);
	if (!wifi.scanning)
		panel_text(SMALL, 452 - panel_text_width(SMALL,
		    translate("Settings", "Refresh")),
		    y + 4, 120, translate("Settings", "Refresh"), ORANGE);
	y += 38;
	for (size_t i = 0; i < wifi.count; i++) {
		const struct wifi_network *n = &wifi.networks[i];
		const int known = n->security != WIFI_OTHER;
		int on;

		wifi_label(n, name);
		if (wifi.connected && strcmp(name, wifi.name) == 0)
			continue;
		on = zone(LEFT, y - 4, WIDE, 68, known ? NETWORK : NOTHING,
		    (int)i, NULL);
		panel_round(LEFT, y, WIDE, 60, 16, on ? CARD_ON : CARD);
		panel_icon(ICON_WIFI, 46, y + 15, signal_color(n->signal));
		panel_text(BOLD, 92, y + 16, known ? 290 : 180, name,
		    known ? CREAM : MUTED);
		if (!known)
			panel_text(SMALL, 330, y + 19, 100,
			    translate("Settings", "not for me"), MUTED);
		else if (n->security != WIFI_OPEN)
			panel_icon(ICON_LOCK, 408, y + 16, MUTED);
		y += 68;
	}
	end(y);
}

static void
draw_password(void)
{
	static const char *const letters[] = { "1234567890", "qwertyuiop",
	    "asdfghjkl", "zxcvbnm" };
	static const char *const signs[] = { "!@#$%^&*()", "-_=+[]{}\\|",
	    ";:'\",.<>?", "/`~" };
	const char *const *keys = s.symbols ? signs : letters;
	char text[WIFI_PASSWORD * 3 + 1] = "", name[33], label[2] = "";
	const size_t length = strlen(s.password);
	const int enough = length >= 8;
	int width, from;

	wifi_label(&s.network, name);
	head(BOLD, name);
	panel_clip(HEAD, END);
	panel_fill(0, HEAD, 480, END - HEAD, BG);
	/* Show the end of a long password: there the user writes. */
	panel_round(LEFT, 92, 262, 56, 16, CARD);
	for (from = 0;; from++) {
		text[0] = '\0';
		for (size_t i = (size_t)from; i < length; i++)
			(void)snprintf(text + strlen(text), 4, "%s",
			    s.reveal ? (char[]){ s.password[i], '\0' } : "•");
		width = panel_text_width(BOLD, text);
		if (width <= 190)
			break;
	}
	if (length == 0)
		panel_text(SMALL, 56, 109, 190,
		    translate("Settings", "Password"), MUTED);
	panel_fill(panel_text(BOLD, 46, 107, 200, text, CREAM) + 2, 106, 2, 28,
	    ORANGE);
	explicit_memset(text, 0, sizeof(text));
	if (zone(238, 88, 56, 64, REVEAL, 0, NULL))
		panel_round(244, 96, 44, 48, 14, CARD_ON);
	panel_icon(s.reveal ? ICON_EYE : ICON_EYE_OFF, 252, 106, MUTED);
	{
		const int on = zone(302, 88, 150, 64, enough ? ENTER : NOTHING, 0,
		    NULL);

		panel_round(302, 92, 150, 56, 16, !enough ? CARD :
		    on ? CREAM : ORANGE);
		panel_text(BOLD, 302 + (150 - panel_text_width(BOLD,
		    translate("Settings", "Join"))) /
		    2, 107, 150, translate("Settings", "Join"), enough ? INK :
		    MUTED);
	}
	panel_text(SMALL, LEFT, 162, WIDE, enough ?
	    translate("Settings", "The password stays on this device.") :
	    translate("Settings", "At least 8 characters."), MUTED);
	for (int row = 0; row < 4; row++) {
		const int count = (int)strlen(keys[row]), y = 192 + row * 58;
		const int x = (480 - count * 47) / 2;

		for (int i = 0; i < count; i++) {
			int c = (unsigned char)keys[row][i], on;

			if (s.shift && c >= 'a' && c <= 'z')
				c -= 'a' - 'A';
			on = zone(x + i * 47, y - 3, 47, 58, KEY, c, NULL);
			panel_round(x + i * 47 + 2, y, 43, 52, 10,
			    on ? ORANGE : CARD);
			label[0] = (char)c;
			panel_text(BOLD, x + i * 47 + 2 + (43 -
			    panel_text_width(BOLD, label)) / 2, y + 13, 43,
			    label, on ? INK : CREAM);
		}
	}
	if (!s.symbols) {
		const int on = zone(4, 363, 66, 58, SHIFT, 0, NULL);

		panel_round(6, 366, 62, 52, 10, on || s.shift ? CREAM : CARD);
		panel_icon(ICON_SHIFT, 23, 378, on || s.shift ? INK : CREAM);
	}
	panel_round(412, 366, 62, 52, 10, zone(410, 363, 70, 58, ERASE, 0,
	    NULL) ? CARD_ON : CARD);
	panel_icon(ICON_ERASE, 429, 378, CREAM);
	panel_round(6, 424, 110, 50, 10, zone(0, 421, 118, 59, SYMBOLS, 0,
	    NULL) ? CARD_ON : CARD);
	panel_text(BOLD, 61 - panel_text_width(BOLD, s.symbols ? "abc" :
	    "#+=") / 2, 436, 100, s.symbols ? "abc" : "#+=", CREAM);
	panel_round(122, 424, 352, 50, 10, zone(120, 421, 360, 59, SPACE, 0,
	    NULL) ? CARD_ON : CARD);
	panel_text(SMALL, 298 - panel_text_width(SMALL,
	    translate("Settings", "space")) / 2, 438, 200,
	    translate("Settings", "space"), MUTED);
}

static void
draw_join(void)
{
	char name[33];
	int y = 250;

	wifi_label(&s.network, name);
	head(TITLE_FONT, translate("Settings", "Connection", "title"));
	panel_clip(HEAD, END);
	panel_fill(0, HEAD, 480, END - HEAD, BG);
	panel_icon(ICON_WIFI, 226, 140, wifi.join == WIFI_JOINED ? MINT :
	    wifi.join == WIFI_REFUSED ? MUTED : ORANGE);
	panel_text(BOLD, 240 - panel_text_width(BOLD, name) / 2, 186, 420, name,
	    CREAM);
	if (wifi.join == WIFI_JOINING) {
		middle(&y,
		    translate("Settings",
		    "Knocking. Ten seconds are usually enough."));
	} else if (wifi.join == WIFI_REFUSED) {
		middle(&y,
		    translate("Settings",
		    "No entry. The password is probably wrong.\n"
		    "I go back to the last network."));
		button(106, 390, 268, translate("Settings", "Try again"),
		    REMEMBER, 1);
	} else if (s.remembered) {
		middle(&y, s.remembered == 1 ?
		    translate("Settings", "Saved. Next time I will find it.") :
		    translate("Settings",
		    "Connected, but I could not save it."));
		button(106, 390, 268, translate("Settings", "Done"), BACK, 1);
	} else {
		middle(&y,
		    translate("Settings",
		    "I am online. Shall I save the network\n"
		    "and join it after a restart?"));
		button(LEFT, 390, 130, translate("Settings", "No"), BACK, 0);
		button(172, 390, 280, translate("Settings", "Save"), REMEMBER,
		    1);
	}
}

static void
draw_voice(void)
{
	int y = begin(translate("Settings", "Voice and character", "title"));

	toggle(&y, translate("Settings", "Answer aloud"), settings.aloud ?
	    translate("Settings", "The text stays on the screen") :
	    translate("Settings", "Only text"), &settings.aloud);
	slider(&y, translate("Settings", "Volume"), &settings.volume, 0);
	slider(&y, translate("Settings", "Humor"), &settings.humor, 0);
	note(&y, settings.humor == 0 ?
	    translate("Settings", "Facts, numbers, silence.") :
	    settings.humor < 50 ?
	    translate("Settings", "I joke rarely, and never about you.") :
	    settings.humor < 90 ?
	    translate("Settings", "A warning: I enjoy this.") :
	    translate("Settings", "This was your choice."));
	end(y);
}

static void
draw_senses(void)
{
	int y = begin(translate("Settings", "Eyes and ears", "title"));

	toggle(&y, translate("Settings", "Camera"), settings.camera ?
	    translate("Settings", "It works only when you look") :
	    translate("Settings", "Closed until you turn it on"),
	    &settings.camera);
	toggle(&y, translate("Settings", "Microphone"), settings.microphone ?
	    translate("Settings", "It listens only after a button") :
	    translate("Settings", "Off"), &settings.microphone);
	toggle(&y, translate("Settings", "Ask before sending"),
	    settings.ask_outside ?
	    translate("Settings", "I send only after a button") :
	    translate("Settings", "I send by myself"),
	    &settings.ask_outside);
	note(&y,
	    translate("Settings", "No picture or sound leaves the device\n"
	    "without your permission."));
	end(y);
}

static void
draw_mind(void)
{
	char text[64], server[64];
	int y = begin(translate("Settings", "Mind", "title"));

	talk_model(text, sizeof(text));
	talk_server(server, sizeof(server));
	fact(&y, translate("Settings", "Server"), server[0] != '\0' ? server :
	    translate("Settings", "not set"));
	fact(&y, translate("Settings", "Model"), text[0] != '\0' ? text :
	    translate("Settings", "not selected"));
	fact(&y, translate("Settings", "Key"), s.ready ?
	    translate("Settings", "yes") : translate("Settings", "no"));
	fact(&y, translate("Settings", "Network"), wifi.connected ?
	    translate("Settings", "Wi-Fi is on") :
	    translate("Settings", "offline"));
	fact(&y, translate("Settings", "Clock"), device_clock_set() ?
	    translate("Settings", "correct") : translate("Settings", "wrong"));
	y += 12;
	note(&y, s.ready ?
	    translate("Settings", "Your words and the board's readings go to\n"
	    "the server only with your question.") :
	    translate("Settings", "Use a computer to write the key into\n"
	    "the file /etc/spark/key."));
	end(y);
}

static void
draw_language(void)
{
	const char *names[LANGUAGE_COUNT];
	int y = begin(translate("Settings", "Language", "title"));

	for (int i = 0; i < LANGUAGE_COUNT; i++)
		names[i] = languages[i].name;
	choice(&y, translate("Settings", "Screen and conversation"), names,
	    LANGUAGE_COUNT, &settings.language);
	note(&y, translate("Settings", "I listen and answer in this language."));
	end(y);
}

static void
draw_screen(void)
{
	const char *const times[] = { translate("Settings", "1 min"),
	    translate("Settings", "5 min"),
	    translate("Settings", "15 min"), translate("Settings", "Never") };
	int y = begin(translate("Settings", "Screen", "title"));

	if (s.no_brightness) {
		note(&y,
		    translate("Settings",
		    "This kernel cannot set the brightness."));
	} else {
		slider(&y, translate("Settings", "Brightness"),
		    &settings.brightness, 10);
		choice(&y, translate("Settings", "Dark without a touch"), times,
		    4, &settings.sleep);
		note(&y,
		    translate("Settings",
		    "The first touch only wakes the screen."));
	}
	end(y);
}

static void
draw_device(void)
{
	char text[64];
	int y = begin(translate("Settings", "Device", "title"));

	device_version(text, sizeof(text));
	fact(&y, translate("Settings", "System"), text);
	device_uptime(text, sizeof(text));
	fact(&y, translate("Settings", "Running for"), text);
	if (s.power.percent >= 0) {
		(void)snprintf(text, sizeof(text),
		    translate("Settings", "%d %%%s, %d.%02d V"),
		    s.power.percent, s.power.milliamps > 0 ?
		    translate("Settings", ", charging") : "",
		    s.power.centivolts / 100,
		    s.power.centivolts % 100);
		fact(&y, translate("Settings", "Battery"), text);
	}
	fact(&y, translate("Settings", "Address"), wifi.address[0] != '\0' ?
	    wifi.address : translate("Settings", "no"));
	y += 18;
	button(106, y, 268, s.restart_at != NEVER ?
	    translate("Settings", "Restarting…") :
	    translate("Settings", "Restart"), RESTART, 0);
	y += 70;
	panel_text(SMALL, 240 - panel_text_width(SMALL,
	    translate("Settings", "Hold the button")) / 2, y, 300,
	    translate("Settings", "Hold the button"), MUTED);
	y += 30;
	end(y);
}

static void
draw_button(void)
{
	const char *const names[] = { translate("Settings", "Voice question"),
	    translate("Settings", "Photo") };
	int y =
	    slot_draw_button(begin(translate("Settings", "Orange button",
	    "title")));

	choice(&y, translate("Settings", "One press"), names, 2,
	    &settings.button);
	note(&y, settings.button ?
	    translate("Settings",
	    "The first press opens the camera, the second\n"
	    "takes a photo, the third gives it to Spark.") :
	    translate("Settings", "Press and speak. Press again to send.\n"
	    "During an answer: a new question."));
	end(y);
}

static void
draw_slot(void)
{
	int y = begin(s.side == SIDE_LEFT ?
	    translate("Settings", "Left slot", "title") :
	    translate("Settings", "Right slot", "title"));

	if (s.module != MODULE_NONE) {
		panel_round(LEFT, y, WIDE, 76, 18, CARD);
		panel_icon(ICON_CHECK, 46, y + 24, MINT);
		panel_text(BOLD, 92, y + 14, 340, s.module == MODULE_CAMERA ?
		    translate("Settings", "I see the camera module") :
		    translate("Settings", "I see a module"), CREAM);
		panel_text(SMALL, 92, y + 42, 340, s.module_name[0] != '\0' ?
		    s.module_name :
		    translate("Settings", "I do not know this one"), MUTED);
		y += 86;
	}
	panel_text(SMALL, LEFT, y + 6, WIDE,
	    translate("Settings", "What shall we connect?"), MUTED);
	y += 38;
	for (size_t i = 0; slot_port(s.side, i) != PORT_NONE; i++) {
		const int port = slot_port(s.side, i);

		menu_row(&y, port_icon(port), port_name(port), port_use(port),
		    PORT);
		/* The row opens the page of this interface. */
		s.zones[s.zone_count - 1].action = CONNECT;
		s.zones[s.zone_count - 1].value = port;
	}
	end(y);
}

static void
draw_port(void)
{
	const int used = settings.slots[s.side] == s.port;
	int y;

	head(BOLD, port_name(s.port));
	panel_clip(HEAD, END);
	panel_fill(0, HEAD, 480, END - HEAD, BG);
	y = slot_draw_port(s.side, s.port, HEAD + 4 - s.scroll) + 6;
	button(LEFT, y, WIDE, used ? translate("Settings", "Free the slot") :
	    translate("Settings", "Connected"), ATTACH,
	    !used);
	y += 72;
	if (!used)
		note(&y,
		    translate("Settings",
		    "It comes to the main page, at its side.\n"
		    "Hold its icon there to free the slot."));
	end(y);
}

static void
draw(void)
{
	static void (*const pages[])(void) = { draw_menu, draw_wifi,
	    draw_password, draw_join, draw_voice, draw_senses, draw_button,
	    draw_mind, draw_language, draw_screen, draw_device, draw_slot, draw_port };

	s.zone_count = 0;
	pages[s.page]();
}

static void
enter(enum page page, uint64_t now)
{
	s.page = page;
	s.scroll = s.speed = 0;
	s.pressed = -1;
	s.glide_at = NEVER;
	s.drawing = 1;
	if (page == MENU || page == WIFI)
		wifi_status();
	if (page == MENU || page == MIND)
		s.ready = talk_ready();
	if (page == WIFI)
		wifi_scan(now);
	if (page == MENU || page == DEVICE)
		device_power(&s.power);
	if (page == SLOT)
		s.module = slot_module(s.side, s.module_name,
		    sizeof(s.module_name));
	s.redraw_at = page == WIFI || page == DEVICE ? now + 5000 :
	    page == SLOT ? now + 2000 : NEVER;
}

static void
forget_password(void)
{
	explicit_memset(s.password, 0, sizeof(s.password));
	s.reveal = s.shift = s.symbols = 0;
}

int
settings_open(enum settings_page page, uint64_t now)
{
	if (panel_open() == -1)
		return -1;
	s.leave = s.touched = s.moved = 0;
	s.side = page == SETTINGS_RIGHT ? SIDE_RIGHT : SIDE_LEFT;
	s.port = settings.slots[s.side];
	enter(page == SETTINGS_MENU ? MENU : page == SETTINGS_MIND ? MIND :
	    s.port == PORT_NONE ? SLOT : PORT, now);
	return 0;
}

void
settings_close(struct eqml_ui *ui)
{
	forget_password();
	wifi_forget_request();
	s.redraw_at = s.glide_at = s.restart_at = NEVER;
	panel_close(ui);
}

static void
back(uint64_t now)
{
	switch (s.page) {
	case MENU:
	case SLOT:
		s.leave = 1;
		break;
	case PORT:
		/* The page of a used slot opens directly. */
		if (settings.slots[s.side] != PORT_NONE)
			s.leave = 1;
		else
			enter(SLOT, now);
		break;
	case PASSWORD:
		forget_password();
		enter(WIFI, now);
		break;
	case JOIN:
		/* An attempt ends in the background. */
		wifi_forget_request();
		enter(WIFI, now);
		break;
	default:
		enter(MENU, now);
		break;
	}
}

static void
type(int c)
{
	const size_t length = strlen(s.password);

	if (length < WIFI_PASSWORD) {
		s.password[length] = (char)c;
		s.password[length + 1] = '\0';
	}
	s.shift = 0;
}

static void
act(const struct zone *z, uint64_t now)
{
	size_t length;

	switch (z->action) {
	case BACK:
		back(now);
		break;
	case OPEN:
		enter((enum page)z->value, now);
		break;
	case CONNECT:
		s.port = z->value;
		enter(PORT, now);
		break;
	case ATTACH:
		settings_attach(s.side, settings.slots[s.side] == s.port ?
		    PORT_NONE : s.port);
		s.leave = 1;
		break;
	case AGAIN:
		wifi_status();
		wifi_scan(now);
		break;
	case NETWORK:
		if (wifi.join == WIFI_JOINING)
			break;
		s.network = s.down_network;
		s.remembered = 0;
		forget_password();
		if (s.network.security == WIFI_OPEN) {
			wifi_join(&s.network, "", now);
			enter(JOIN, now);
		} else {
			enter(PASSWORD, now);
		}
		break;
	case KEY:
		type(z->value);
		break;
	case SPACE:
		type(' ');
		break;
	case SHIFT:
		s.shift = !s.shift;
		break;
	case SYMBOLS:
		s.symbols = !s.symbols;
		break;
	case ERASE:
		length = strlen(s.password);
		if (length != 0)
			s.password[length - 1] = '\0';
		break;
	case REVEAL:
		s.reveal = !s.reveal;
		break;
	case ENTER:
		wifi_join(&s.network, s.password, now);
		forget_password();
		enter(JOIN, now);
		break;
	case REMEMBER:
		if (wifi.join == WIFI_REFUSED) {
			wifi_forget_request();
			enter(s.network.security == WIFI_OPEN ? WIFI : PASSWORD,
			    now);
		} else {
			s.remembered = wifi_remember() == 0 ? 1 : -1;
		}
		break;
	case TOGGLE:
		*z->target = !*z->target;
		save();
		break;
	case CHOOSE:
		*z->target = z->value;
		use_language();
		save();
		break;
	case SLIDE:
		if (z->target == &settings.volume)
			(void)device_volume(settings.volume);
		save();
		break;
	case NONE:
	case RESTART:
	case NOTHING:
		break;
	}
}

static void
slide(const struct zone *z, int x)
{
	int value = (x - z->x) * 100 / z->width;

	value = value < z->value ? z->value : value > 100 ? 100 : value;
	if (value == *z->target)
		return;
	*z->target = value;
	if (z->target == &settings.brightness)
		(void)device_brightness(value);
}

static void
scroll_to(int to)
{
	const int most = s.height - (END - HEAD);

	if (to > most)
		to = most;
	if (to < 0)
		to = 0;
	if (to == s.scroll)
		s.speed = 0;
	s.scroll = to;
}

static int
has_list(void)
{
	return s.page != PASSWORD && s.page != JOIN;
}

/* Report whether the finger is still near the place that it touched. */
static int
on_zone(const struct zone *z, int x, int y)
{
	return x >= z->x - SLIP && x < z->x + z->width + SLIP &&
	    y >= z->y - SLIP && y < z->y + z->height + SLIP;
}

int
settings_pointer(enum eqml_phase phase, int x, int y, uint64_t now)
{
	struct zone z = { .action = NONE };

	switch (phase) {
	case EQML_DOWN:
		s.touched = 1;
		s.pressed = -1;
		/* The zone on top is the last one. The list is below the head. */
		for (size_t i = s.zone_count; i-- > 0;) {
			const struct zone *t = &s.zones[i];

			if (x >= t->x && x < t->x + t->width && y >= t->y &&
			    y < t->y + t->height &&
			    (y >= HEAD) == (t->action != BACK || t->y >= HEAD)) {
				s.pressed = (int)i;
				break;
			}
		}
		/* A touch stops the list, and does nothing else then. */
		s.moved = s.speed != 0;
		s.speed = 0;
		s.glide_at = NEVER;
		s.down_y = s.last_y = y;
		s.moved_at = now;
		if (s.pressed != -1 && !s.moved) {
			s.down = z = s.zones[s.pressed];
			if (z.action == NETWORK)
				s.down_network = wifi.networks[z.value];
			if (z.action == SLIDE)
				slide(&z, x);
			if (z.action == RESTART)
				s.restart_at = now + 1500;
		}
		s.drawing = 1;
		break;
	case EQML_MOVE:
		/* The panel first reports the way to the new touch. */
		if (!s.touched)
			break;
		if (s.pressed != -1 && !s.moved && s.down.action == SLIDE) {
			slide(&s.down, x);
			s.drawing = 1;
			break;
		}
		if (!has_list() || (!s.moved && abs(y - s.down_y) < SLIP))
			break;
		if (!s.moved) {
			/* Start here, so that the list does not jump. */
			s.restart_at = NEVER;
			s.moved = 1;
			s.last_y = y;
			s.moved_at = now;
			s.drawing = 1;
			break;
		}
		if (now > s.moved_at)
			s.speed = (s.last_y - y) * 256 /
			    (int)(now - s.moved_at);
		scroll_to(s.scroll + s.last_y - y);
		s.last_y = y;
		s.moved_at = now;
		s.drawing = 1;
		break;
	case EQML_UP:
	case EQML_CANCEL:
		if (!s.touched)
			break;
		s.touched = 0;
		s.restart_at = NEVER;
		if (s.pressed != -1 && !s.moved)
			z = s.down;
		s.pressed = -1;
		s.drawing = 1;
		if (phase == EQML_UP && !s.moved &&
		    (z.action == SLIDE || on_zone(&z, x, y)))
			act(&z, now);
		/* A quick movement continues for a moment. */
		if (s.moved && now < s.moved_at + 80 && abs(s.speed) > 32)
			s.glide_at = now + 16;
		else
			s.speed = 0;
		break;
	}
	return s.leave;
}

int
settings_wait(uint64_t now)
{
	const uint64_t due[] = { s.glide_at, s.redraw_at, s.restart_at };
	int timeout = wifi_wait(now);

	if (s.drawing)
		return 0;
	for (size_t i = 0; i < COUNT(due); i++) {
		if (due[i] == NEVER)
			continue;
		if (due[i] <= now)
			return 0;
		if (timeout < 0 || due[i] - now < (uint64_t)timeout)
			timeout = (int)(due[i] - now);
	}
	return timeout;
}

int
settings_work(struct eqml_ui *ui, uint64_t now)
{
	if (now >= s.glide_at) {
		scroll_to(s.scroll + s.speed / 16);
		s.speed = s.speed * 15 / 16;
		s.glide_at = abs(s.speed) > 16 ? now + 16 : NEVER;
		if (s.glide_at == NEVER)
			s.speed = 0;
		s.drawing = 1;
	}
	if (now >= s.restart_at) {
		s.restart_at = NEVER;
		device_restart();
	}
	if (now >= s.redraw_at) {
		if (s.page == SLOT) {
			const enum module old = s.module;

			s.module = slot_module(s.side, s.module_name,
			    sizeof(s.module_name));
			s.redraw_at = now + 2000;
			s.drawing |= old != s.module;
		} else {
			wifi_status();
			s.redraw_at = now + 5000;
			s.drawing = 1;
		}
	}
	if (wifi_work(now))
		s.drawing = 1;
	if (!s.drawing)
		return 0;
	s.drawing = 0;
	draw();
	return panel_show(ui) == -1 ? -1 : 1;
}
