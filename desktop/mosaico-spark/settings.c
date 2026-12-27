/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * The settings of Spark. The pages are in Settings.qml and Slots.qml. This file
 * gives the values to their properties and does what their signals ask for.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "colors.h"
#include "device.h"
#include "mosaico-spark.h"
#include "mosaico-spark-ts.h"
#include "translate.h"
#include "settings.h"
#include "sound.h"
#include "status.h"
#include "talk.h"
#include "wifi.h"

#ifndef SETTINGS_FILE
#define SETTINGS_FILE "/var/db/spark-ui.conf"
#endif
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define NEVER UINT64_MAX
#define LOOK_MS 50		/* at the pins of an interface */
#define SLIDE 72		/* pixels, for a new page */
#define N(name) eqml_spark_node_##name
#define P(name) eqml_spark_property_##name
#define T(name) eqml_spark_text_##name
#define ROWS eqml_spark_count_pages_networks

/* The numbers of the pages and of joinState in Spark.qml. */
enum page { CLOSED, MENU, WIFI, PASSWORD, JOIN, VOICE, SENSES, BUTTON, MIND,
	LANGUAGE, SCREEN, DEVICE, SOUNDS, SLOT, PORT };
enum { SAVED = WIFI_REFUSED + 1, NOT_SAVED };
/* Settings.qml counts on these numbers. */
_Static_assert(WIFI_JOINING == 1 && WIFI_JOINED == 2 && WIFI_REFUSED == 3 &&
    ROWS == WIFI_NETWORKS, "Spark.qml has other numbers");

struct settings settings = { .camera = 1, .microphone = 1, .ask_outside = 1,
    .aloud = 1, .volume = 67, .humor = 40, .brightness = 100, .sleep = 2,
    .sound_level = 40, .sound_kinds = SOUND_KINDS, .motion = 1,
    .nap = 1,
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
	{ "button", &settings.button, JOB_SCREEN },
	{ "left", &settings.slots[SIDE_LEFT], PORT_LAST },
	{ "right", &settings.slots[SIDE_RIGHT], PORT_LAST },
	{ "brightness", &settings.brightness, 100 },
	{ "sleep", &settings.sleep, 3 }, { "rest", &settings.rest, REST_DARK },
	{ "motion", &settings.motion, 1 }, { "nap", &settings.nap, 1 },
	{ "sound-level", &settings.sound_level, 100 },
	{ "sound-kinds", &settings.sound_kinds, SOUND_ALL },
	{ "language", &settings.language, LANGUAGE_COUNT - 1 }
};
static const char *const languages[LANGUAGE_COUNT] = {
	[LANGUAGE_RU] = "ru", [LANGUAGE_EN] = "en"
};
static const uint64_t sleep_ms[] = { 60000, 300000, 900000, 0 };

static struct {
	enum page page;
	uint64_t now, redraw_at, look_at;
	int changed;		/* the properties are old */
	/* The networks on the screen, without the current one. */
	struct wifi_network rows[ROWS];
	int row_count;
	struct wifi_network touched, network;
	char password[WIFI_PASSWORD + 1];
	int reveal;
	int no_brightness, remembered, ready;
	enum side side;		/* of the pages about a connector */
	int port;
	enum module module;
	char module_name[33];
	enum wifi_join join;	/* the last state of wifi.join */
	int leave, failed;
} s = { .redraw_at = NEVER, .look_at = NEVER };

const char *
settings_language(void)
{
	return languages[settings.language];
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

/* These fail only without memory or for a wrong number, and then the program
 * stops. */
static void
number(struct eqml_ui *ui, size_t property, int value)
{
	if (eqml_ui_set_int(ui, property, value) == -1)
		s.failed = 1;
}

static void
words(struct eqml_ui *ui, size_t slot, const char *text)
{
	char part[EQML_STRING_CAP];

	(void)readable(part, sizeof(part), text);
	if (eqml_ui_set(ui, slot, part) == -1)
		s.failed = 1;
	/* It can be the password. */
	explicit_memset(part, 0, sizeof(part));
}

const char *
readable(char *copy, size_t size, const char *utf8)
{
	size_t to = 0;
	uint32_t code;

	while (*utf8 != '\0' && to + 5 <= size) {
		const size_t length = eqml_next_letter(utf8, &code);

		if (length == 0) {
			copy[to++] = '?';
			utf8++;
			continue;
		}
		memcpy(copy + to, utf8, length);
		to += length;
		utf8 += length;
	}
	copy[to] = '\0';
	return copy;
}

static const struct eqml_bitmap *
image(size_t node)
{
	return eqml_spark.program->nodes[node].bitmap;
}

static void
show_networks(struct eqml_ui *ui)
{
	char name[33];

	s.row_count = 0;
	for (size_t i = 0; i < wifi.count && s.row_count < ROWS; i++) {
		const struct wifi_network *n = &wifi.networks[i];
		const size_t at = (size_t)s.row_count *
		    eqml_spark_step_pages_networks;
		const int known = n->security != WIFI_OTHER;

		wifi_label(n, name);
		if (wifi.connected && strcmp(name, wifi.name) == 0)
			continue;
		words(ui, T(pages_networks_item_name) + (size_t)s.row_count *
		    eqml_spark_text_step_pages_networks, name);
		if (eqml_ui_set_color(ui, N(pages_networks_item_name) + at,
		    known ? CREAM : MUTED) == -1 ||
		    eqml_ui_set_bitmap(ui, N(pages_networks_item_strength) + at,
		    image(n->signal > -67 ? N(signalStrong) :
		    n->signal > -78 ? N(signalGood) : N(signalWeak))) == -1 ||
		    eqml_ui_set_visible(ui, N(pages_networks_item_strange) + at,
		    !known) == -1 ||
		    eqml_ui_set_visible(ui, N(pages_networks_item_lock) + at,
		    known && n->security != WIFI_OPEN) == -1 ||
		    eqml_ui_set_visible(ui, N(pages_networks_item_area) + at,
		    known) == -1)
			s.failed = 1;
		s.rows[s.row_count++] = *n;
	}
	number(ui, P(networkCount), s.row_count);
}

/* Show the end of a long password: there the user writes. */
static void
show_password(struct eqml_ui *ui)
{
	char text[WIFI_PASSWORD * 3 + 1] = "";
	struct eqml_text label = { .prefix = text, .binding = -1,
	    .pixel_size = 21, .layout.font =
	    eqml_spark.program->nodes[N(pages_password)].layout.font };
	struct eqml_text_shape shape = { .width = 0 };
	const size_t length = strlen(s.password);

	for (size_t from = 0; from <= length; from++) {
		size_t to = 0;

		for (size_t i = from; i < length; i++) {
			if (s.reveal) {
				text[to++] = s.password[i];
			} else {
				memcpy(text + to, "•", 3);
				to += 3;
			}
		}
		text[to] = '\0';
		if (eqml_text_shape(NULL, NULL, &label, &shape) == -1 ||
		    shape.width <= 190)
			break;
	}
	words(ui, T(password), text);
	explicit_memset(text, 0, sizeof(text));
	number(ui, P(enough), length >= 8);
	number(ui, P(reveal), s.reveal);
}

static void
show_power(struct eqml_ui *ui)
{
	char text[64];
	struct power power;
	const int plugged = status_battery(&power);

	(void)snprintf(text, sizeof(text),
	    translate("Settings", "%d %%%s, %d.%02d V"), power.percent,
	    plugged ? translate("Settings", ", charging") : "",
	    power.centivolts / 100, power.centivolts % 100);
	words(ui, T(batteryState), text);
}

/* Give all values. The Runtime draws only what is different. */
static void
show(struct eqml_ui *ui)
{
	const struct { size_t property; int value; } values[] = {
		{ P(page), s.page }, { P(wifiAvailable), wifi.available },
		{ P(wifiConnected), wifi.connected },
		{ P(wifiScanning), wifi.scanning },
		{ P(joinState), s.remembered == 1 ? SAVED : s.remembered == -1 ?
		    NOT_SAVED : (int)wifi.join },
		{ P(camera), settings.camera },
		{ P(microphone), settings.microphone },
		{ P(askOutside), settings.ask_outside },
		{ P(aloud), settings.aloud }, { P(volume), settings.volume },
		{ P(humor), settings.humor }, { P(buttonJob), settings.button },
		{ P(language), settings.language },
		{ P(canDim), !s.no_brightness },
		{ P(brightness), settings.brightness },
		{ P(sleep), settings.sleep }, { P(rest), settings.rest },
		{ P(motion), settings.motion }, { P(nap), settings.nap },
		{ P(soundLevel), settings.sound_level },
		{ P(soundKinds), settings.sound_kinds },
		{ P(ready), s.ready },
		{ P(clockSet), device_clock_set() }, { P(side), s.side },
		{ P(module), s.module },
		{ P(portUsed), s.port != PORT_NONE &&
		    settings.slots[s.side] == s.port }
	};
	char text[64];

	for (size_t i = 0; i < COUNT(values); i++)
		number(ui, values[i].property, values[i].value);
	words(ui, T(wifiName), wifi.name);
	words(ui, T(wifiAddress), wifi.address);
	switch (s.page) {
	case MENU:
	case MIND:
		talk_model(text, sizeof(text));
		words(ui, T(model), text);
		talk_server(text, sizeof(text));
		words(ui, T(server), text);
		show_power(ui);
		break;
	case WIFI:
		show_networks(ui);
		break;
	case PASSWORD:
	case JOIN:
		wifi_label(&s.network, text);
		words(ui, T(networkName), text);
		show_password(ui);
		break;
	case DEVICE:
		device_version(text, sizeof(text));
		words(ui, T(version), text);
		device_uptime(text, sizeof(text));
		words(ui, T(uptime), text);
		show_power(ui);
		break;
	case SLOT:
		words(ui, T(moduleName), s.module_name);
		if (slot_show_list(ui, s.side) == -1)
			s.failed = 1;
		break;
	case PORT:
		if (slot_show_port(ui, s.side, s.port) == -1)
			s.failed = 1;
		break;
	default:
		break;
	}
}

static void
slide_in(struct eqml_ui *ui, int32_t from)
{
	static const size_t parts[] = { N(pages), N(slotPages) };

	for (size_t i = 0; i < COUNT(parts); i++)
		if (eqml_ui_animate(ui, parts[i], EQML_AXIS_X, from, 0,
		    EQML_LINEAR) == -1 || eqml_ui_animate(ui, parts[i],
		    EQML_AXIS_X, 0, 240, EQML_OUT_CUBIC) == -1)
			s.failed = 1;
}

static void
enter(struct eqml_ui *ui, enum page page)
{
	static const size_t lists[] = { [MENU] = N(pages_menu_list),
		[WIFI] = N(pages_wifi_list), [VOICE] = N(pages_voice_list),
		[SENSES] = N(pages_senses_list), [BUTTON] = N(pages_button_list),
		[MIND] = N(pages_mind_list), [LANGUAGE] = N(pages_speech_list),
		[SCREEN] = N(pages_light_list), [DEVICE] = N(pages_device_list),
		[SOUNDS] = N(pages_sounds_list),
		[SLOT] = N(slotPages_slot_list), [PORT] = N(slotPages_port_list) };

	/* A page has a smaller number than the pages that it opens. */
	const int earlier = page < s.page;

	s.page = page;
	s.changed = 1;
	if (lists[page] != 0 && eqml_ui_set_content_y(ui, lists[page], 0) == -1)
		s.failed = 1;
	if (page == MENU || page == WIFI)
		wifi_status();
	if (page == MENU || page == MIND)
		s.ready = talk_ready();
	if (page == WIFI)
		wifi_scan(s.now);
	if (page == SLOT)
		s.module = slot_module(s.side, s.module_name,
		    sizeof(s.module_name));
	s.redraw_at = page == WIFI || page == DEVICE ? s.now + 5000 :
	    page == SLOT ? s.now + 2000 : NEVER;
	slot_close(ui);
	s.look_at = NEVER;
	/* A deeper page comes from the right, and an earlier one from the
	 * left. */
	slide_in(ui, earlier ? -SLIDE : SLIDE);
	if (page == PORT && slot_open(ui, s.side, s.port))
		s.look_at = s.now + LOOK_MS;
}

static void
forget_password(struct eqml_ui *ui)
{
	explicit_memset(s.password, 0, sizeof(s.password));
	s.reveal = 0;
	number(ui, P(shift), 0);
	number(ui, P(symbols), 0);
	words(ui, T(password), "");
}

void
settings_open(struct eqml_ui *ui, enum settings_page page, uint64_t now)
{
	s.now = now;
	s.leave = 0;
	s.side = page == SETTINGS_RIGHT ? SIDE_RIGHT : SIDE_LEFT;
	s.port = settings.slots[s.side];
	enter(ui, page == SETTINGS_MENU ? MENU : page == SETTINGS_MIND ? MIND :
	    s.port == PORT_NONE ? SLOT : PORT);
}

void
settings_close(struct eqml_ui *ui)
{
	forget_password(ui);
	wifi_forget_request();
	slot_close(ui);
	s.redraw_at = s.look_at = NEVER;
	s.changed = 0;
	s.page = CLOSED;
	number(ui, P(page), CLOSED);
}

static void
back(struct eqml_ui *ui)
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
			enter(ui, SLOT);
		break;
	case PASSWORD:
		forget_password(ui);
		enter(ui, WIFI);
		break;
	case JOIN:
		/* An attempt ends in the background. */
		wifi_forget_request();
		enter(ui, WIFI);
		break;
	default:
		enter(ui, MENU);
		break;
	}
}

static void
scan(struct eqml_ui *ui)
{
	(void)ui;
	wifi_status();
	wifi_scan(s.now);
}

/* The list can change before the finger goes up. */
static void
touch_network(struct eqml_ui *ui)
{
	const int row = eqml_ui_argument(ui, 0);

	if (row < s.row_count)
		s.touched = s.rows[row];
}

static void
choose_network(struct eqml_ui *ui)
{
	if (wifi.join == WIFI_JOINING)
		return;
	s.network = s.touched;
	s.remembered = 0;
	forget_password(ui);
	if (s.network.security == WIFI_OPEN) {
		wifi_join(&s.network, "", s.now);
		enter(ui, JOIN);
	} else {
		enter(ui, PASSWORD);
	}
}

static void
type(struct eqml_ui *ui)
{
	const size_t length = strlen(s.password);

	if (length < WIFI_PASSWORD) {
		s.password[length] = (char)eqml_ui_argument(ui, 0);
		s.password[length + 1] = '\0';
	}
	number(ui, P(shift), 0);
}

static void
erase(struct eqml_ui *ui)
{
	const size_t length = strlen(s.password);

	(void)ui;
	if (length != 0)
		s.password[length - 1] = '\0';
}

static void
reveal(struct eqml_ui *ui)
{
	(void)ui;
	s.reveal = !s.reveal;
}

static void
join(struct eqml_ui *ui)
{
	wifi_join(&s.network, s.password, s.now);
	forget_password(ui);
	enter(ui, JOIN);
}

/* Yes after an attempt: try it again, or save the network. */
static void
answer(struct eqml_ui *ui)
{
	if (wifi.join == WIFI_REFUSED) {
		wifi_forget_request();
		enter(ui, s.network.security == WIFI_OPEN ? WIFI : PASSWORD);
	} else {
		s.remembered = wifi_remember() == 0 ? 1 : -1;
	}
}

static void
toggle(struct eqml_ui *ui)
{
	int *const targets[] = { &settings.camera, &settings.microphone,
	    &settings.ask_outside, &settings.aloud, &settings.motion,
	    &settings.nap };
	int *target = targets[eqml_ui_argument(ui, 0)];

	*target = !*target;
	sound_play(*target ? SOUND_ON : SOUND_OFF);
	save();
}

static void
toggle_sound(struct eqml_ui *ui)
{
	const int kind = eqml_ui_argument(ui, 0);

	settings.sound_kinds ^= 1 << kind;
	if ((settings.sound_kinds >> kind & 1) != 0)
		sound_show((enum sound_kind)kind);
	save();
}

enum { VOLUME, HUMOR, BRIGHTNESS, SOUND_LEVEL };

static void
slide(struct eqml_ui *ui)
{
	int *const targets[] = { [VOLUME] = &settings.volume,
	    [HUMOR] = &settings.humor, [BRIGHTNESS] = &settings.brightness,
	    [SOUND_LEVEL] = &settings.sound_level };
	const int what = eqml_ui_argument(ui, 0);

	*targets[what] = eqml_ui_argument(ui, 1);
	if (what == BRIGHTNESS)
		(void)device_brightness(settings.brightness);
}

static void
slid(struct eqml_ui *ui)
{
	const int what = eqml_ui_argument(ui, 0);

	if (what == VOLUME)
		(void)device_volume(settings.volume);
	if (what == VOLUME || what == SOUND_LEVEL)
		sound_show(KIND_ANSWER);
	save();
}

static void
choose(struct eqml_ui *ui)
{
	int *const targets[] = { &settings.button, &settings.language,
	    &settings.sleep, &settings.rest };
	int *target = targets[eqml_ui_argument(ui, 0)];

	*target = eqml_ui_argument(ui, 1);
	if (target == &settings.language) {
		use_language();
		if (eqml_ui_retranslate(ui) == -1)
			s.failed = 1;
	}
	save();
}

static void
restart(struct eqml_ui *ui)
{
	(void)ui;
	device_restart();
}

static void
open_page(struct eqml_ui *ui)
{
	enter(ui, (enum page)eqml_ui_argument(ui, 0));
}

static void
show_port(struct eqml_ui *ui)
{
	s.port = slot_port(s.side, (size_t)eqml_ui_argument(ui, 0));
	enter(ui, PORT);
}

static void
attach(struct eqml_ui *ui)
{
	const int free = settings.slots[s.side] == s.port;

	(void)ui;
	sound_play(free ? SOUND_FREE : SOUND_ATTACH);
	settings_attach(s.side, free ? PORT_NONE : s.port);
	s.leave = 1;
}

int
settings_signal(struct eqml_ui *ui, const char *name, uint64_t now)
{
	static const struct {
		const char *name;
		void (*work)(struct eqml_ui *);
	} signals[] = {
		{ "openPage", open_page }, { "back", back }, { "scan", scan },
		{ "touchNetwork", touch_network },
		{ "chooseNetwork", choose_network }, { "type", type },
		{ "erase", erase }, { "revealPassword", reveal },
		{ "join", join }, { "answer", answer }, { "toggle", toggle },
		{ "toggleSound", toggle_sound },
		{ "slide", slide }, { "slid", slid }, { "choose", choose },
		{ "restart", restart }, { "showPort", show_port },
		{ "attach", attach }, { "light", slot_light }
	};

	for (size_t i = 0; i < COUNT(signals); i++) {
		if (strcmp(name, signals[i].name) != 0)
			continue;
		s.now = now;
		s.changed = 1;
		signals[i].work(ui);
		return 1;
	}
	return 0;
}

int
settings_left(void)
{
	return s.leave;
}

int
settings_wait(uint64_t now)
{
	const uint64_t next = s.redraw_at < s.look_at ? s.redraw_at : s.look_at;
	int timeout = wifi_wait(now);

	if (s.changed || next <= now)
		return 0;
	if (next != NEVER && (timeout < 0 || next - now < (uint64_t)timeout))
		timeout = (int)(next - now);
	return timeout;
}

int
settings_work(struct eqml_ui *ui, uint64_t now)
{
	int looked = 0;

	s.now = now;
	if (now >= s.redraw_at) {
		if (s.page == SLOT) {
			s.module = slot_module(s.side, s.module_name,
			    sizeof(s.module_name));
			s.redraw_at = now + 2000;
		} else {
			wifi_status();
			s.redraw_at = now + 5000;
		}
		s.changed = 1;
	}
	if (wifi_work(now))
		s.changed = 1;
	if (wifi.join != s.join) {
		s.join = wifi.join;
		if (s.page == JOIN && (s.join == WIFI_JOINED ||
		    s.join == WIFI_REFUSED))
			sound_play(s.join == WIFI_JOINED ? SOUND_ANSWER :
			    SOUND_FAIL);
	}
	if (now >= s.look_at) {
		s.look_at = now + LOOK_MS;
		looked = slot_look(ui);
	}
	if (!s.changed)
		return looked;
	s.changed = 0;
	show(ui);
	return s.failed ? -1 : 1;
}
