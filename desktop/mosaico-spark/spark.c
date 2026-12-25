/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * Spark, the companion on the screen of ESP-Mosaico: the main page, the camera
 * and the orange button. talk.c has the questions, settings.c the lists.
 */

#include <sys/types.h>
#include <sys/resource.h>

#include <signal.h>
#include <string.h>

#include "camera.h"
#include "device.h"
#include "lang.h"
#include "mosaico-spark.h"
#include "mosaico-spark-words.h"
#include "panel.h"
#include "say.h"
#include "settings.h"
#include "slots.h"
#include "spark.h"
#include "status.h"
#include "talk.h"
#include "wifi.h"

#define N(name) eqml_spark_node_##name
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define NEVER UINT64_MAX

#define SLOTS_MS 3000

enum page { HOME, LOOK, SETTINGS, ASK };
enum eyes { OPEN, HALF, SHUT, HAPPY };
enum speech { HELLO, FREE, DEAF };
enum event { TALK, TAP_LEFT, TAP_RIGHT, FREE_LEFT, FREE_RIGHT, CLOSE, SHOT, RETAKE, USE, POKE, CONFIGURE };

/* In the order of enum event. */
static const char *const signals[] = { "talk", "tapLeft", "tapRight",
	"freeLeft", "freeRight", "closePage", "shot", "retake", "use", "poke", "settings" };
static const size_t pages[] = { N(homePage), N(lookPage), N(panelPage),
	N(panelPage) };
static const size_t rings[] = { N(ring0), N(ring1), N(ring2), N(ring3) };
static const size_t eyes[] = { N(eyesOpen), N(eyesHalf), N(eyesShut),
	N(eyesHappy) };

/* The pictures with words, for each language in the order of lang/. */
#define WORDS(l) { eqml_words_node_##l##Hello, eqml_words_node_##l##Free, \
	eqml_words_node_##l##Deaf, eqml_words_node_##l##Talk, \
	eqml_words_node_##l##Aim, eqml_words_node_##l##Wait, \
	eqml_words_node_##l##None, eqml_words_node_##l##Shot, \
	eqml_words_node_##l##Use, eqml_words_node_##l##Retake }
static const size_t words[LANG_COUNT][10] = {
	[LANG_RU] = WORDS(ru), [LANG_EN] = WORDS(en), [LANG_ZH] = WORDS(zh)
};
static const size_t word_places[10] = { N(sayHello), N(sayFree), N(sayDeaf),
	N(doTalk), N(aim), N(cameraWait), N(cameraNone), N(doShot), N(doUse),
	N(doRetake) };

static struct {
	struct eqml_ui *ui;
	enum page page;
	enum event queue[8];
	unsigned int queued;
	int error;
	unsigned int ring, blink;
	uint32_t noise;
	uint64_t now;
	uint64_t ring_at, blink_at, slots_at, wifi_at, touched_at;
	int asleep, waking, real, button;
	enum mood mood;
} spark = { .button = -1 };

/* The UI functions fail only without memory or for a wrong node. The program
 * then stops at the end of the current step. */
static void
visible(size_t node, int on)
{
	if (eqml_ui_set_visible(spark.ui, node, on) == -1)
		spark.error = 1;
}

static void
move(size_t node, enum eqml_axis axis, int32_t to, uint32_t ms,
    enum eqml_easing easing)
{
	if (eqml_ui_animate(spark.ui, node, axis, to, ms, easing) == -1)
		spark.error = 1;
}

static void
one_of(const size_t *nodes, size_t count, size_t on)
{
	size_t i;

	for (i = 0; i < count; i++)
		visible(nodes[i], i == on);
}

static unsigned int
random_below(unsigned int limit)
{
	spark.noise = spark.noise * 1103515245U + 12345U;
	return (spark.noise >> 16) % limit;
}

/* Turn the face to a side: Spark looks at the thing that it works with. */
static void
gaze(int32_t x, int32_t y)
{
	move(N(face), EQML_AXIS_X, 61 + x, 260, EQML_OUT_CUBIC);
	move(N(face), EQML_AXIS_Y, 76 + y, 260, EQML_OUT_CUBIC);
}

static void
set_eyes(enum eyes e, uint32_t ms)
{
	one_of(eyes, COUNT(eyes), e);
	spark.blink = 0;
	spark.blink_at = spark.now + ms;
}

static void
say(enum speech what)
{
	static const size_t speeches[] = { N(sayHello), N(sayFree), N(sayDeaf) };

	one_of(speeches, COUNT(speeches), what);
	move(N(speech), EQML_AXIS_Y, 16, 0, EQML_LINEAR);
	move(N(speech), EQML_AXIS_Y, 0, 340, EQML_OUT_CUBIC);
}

static void
go(enum page page)
{
	const int with_ring = page == HOME || page == ASK;

	if (spark.page == LOOK && page != LOOK)
		camera_show(0);
	spark.page = page;
	for (size_t i = 0; i < COUNT(pages); i++)
		if (pages[i] != pages[page])
			visible(pages[i], 0);
	visible(pages[page], 1);
	visible(N(stage), with_ring);
	visible(N(slots), with_ring);
	visible(N(wave), 0);
	visible(N(waveStill), 0);
	visible(N(face), 1);
	if (with_ring) {
		spark.ring_at = spark.now;
		gaze(0, 0);
		set_eyes(OPEN, 1800);
	} else {
		spark.ring_at = spark.blink_at = NEVER;
	}
	move(pages[page], EQML_AXIS_Y, 24, 0, EQML_LINEAR);
	move(pages[page], EQML_AXIS_Y, 0, 320, EQML_OUT_CUBIC);
}

static void
show_words(void)
{
	for (size_t i = 0; i < COUNT(word_places); i++)
		if (eqml_ui_set_bitmap(spark.ui, word_places[i],
		    eqml_words.program->nodes[words[lang_now][i]].bitmap) == -1)
			spark.error = 1;
}

static void
settle(void)
{
	go(HOME);
	say(HELLO);
}

static void
configure(enum settings_page page)
{
	if (settings_open(page, spark.now) == -1)
		return;
	if (panel_from(spark.ui, 0) == -1)
		spark.error = 1;
	go(SETTINGS);
}

static void
deaf(void)
{
	settle();
	say(DEAF);
	set_eyes(SHUT, 1200);
}

static void
look(void)
{
	if (!settings.camera) {
		deaf();
		return;
	}
	/* The user has not said that there is a camera. */
	if (settings.slots[SIDE_LEFT] != PORT_CAMERA) {
		configure(SETTINGS_LEFT);
		return;
	}
	go(LOOK);
	visible(N(aimButtons), 1);
	visible(N(useButtons), 0);
	camera_show(1);
}

static void
ask(int photo)
{
	/* Without a key there is nobody to ask: show where it goes. */
	if (!spark.real) {
		talk_drop_photo();
		configure(SETTINGS_MIND);
		return;
	}
	/* The recording and the page need the memory of the camera. */
	if (photo)
		camera_finish();
	if (talk_open(photo, settings.microphone) == -1) {
		talk_drop_photo();
		if (photo)
			camera_show(1);
		return;
	}
	if (panel_from(spark.ui, TALK_TOP) == -1)
		spark.error = 1;
	go(ASK);
	spark.mood = MOOD_CALM;
}

/* Show at the sides what the user connected. The color of the name tells if the
 * system sees the module or can use the interface. */
static void
look_at_slots(void)
{
	char name[33];

	for (int i = 0; i < 2; i++) {
		const enum side side = i == 0 ? SIDE_LEFT : SIDE_RIGHT;
		const int port = settings.slots[side];
		const enum module module = port == PORT_CAMERA ||
		    port == PORT_MODULE ? slot_module(side, name,
		    sizeof(name)) : MODULE_NONE;

		if (status_slot(spark.ui, side, port, port_live(port,
		    module)) == -1)
			spark.error = 1;
	}
	spark.slots_at = spark.now + SLOTS_MS;
}

/* A long touch: the tab goes out of the screen, and the plus comes back. */
static void
release(enum side side)
{
	const size_t tab = side == SIDE_LEFT ? N(leftSlot) : N(rightSlot);

	if (settings.slots[side] == PORT_NONE)
		return;
	settings_attach(side, PORT_NONE);
	look_at_slots();
	move(tab, EQML_AXIS_X, side == SIDE_LEFT ? -72 : 480, 0, EQML_LINEAR);
	move(tab, EQML_AXIS_X, side == SIDE_LEFT ? -12 : 420, 420,
	    EQML_OUT_BACK);
	gaze(side == SIDE_LEFT ? -12 : 12, 0);
	say(FREE);
}

static void
handle(enum event event)
{
	switch (event) {
	case TALK:
		if (spark.page == HOME)
			ask(0);
		break;
	case TAP_LEFT:
	case TAP_RIGHT:
		if (spark.page != HOME)
			break;
		if (event == TAP_LEFT &&
		    settings.slots[SIDE_LEFT] == PORT_CAMERA)
			look();
		else
			configure(event == TAP_LEFT ? SETTINGS_LEFT :
			    SETTINGS_RIGHT);
		break;
	case FREE_LEFT:
	case FREE_RIGHT:
		if (spark.page == HOME)
			release(event == FREE_LEFT ? SIDE_LEFT : SIDE_RIGHT);
		break;
	case CLOSE:
		talk_drop_photo();
		settle();
		break;
	case SHOT:
		if (camera_state() == CAMERA_FAILED) {
			settle();
		} else if (camera_state() == CAMERA_LIVE) {
			camera_shoot(talk_new_photo());
			visible(N(aimButtons), 0);
			visible(N(useButtons), 1);
		}
		break;
	case RETAKE:
		camera_release();
		talk_drop_photo();
		visible(N(aimButtons), 1);
		visible(N(useButtons), 0);
		break;
	case USE:
		if (camera_state() == CAMERA_HELD)
			ask(1);
		break;
	case CONFIGURE:
		if (spark.page == HOME)
			configure(SETTINGS_MENU);
		break;
	case POKE:
		if (spark.page == HOME)
			set_eyes(HAPPY, 900);
		break;
	}
}

/* The orange button does the next step of its job on each page. */
static void
press(void)
{
	spark.touched_at = spark.now;
	if (spark.asleep) {
		spark.asleep = 0;
		(void)device_brightness(settings.brightness);
	}
	switch (spark.page) {
	case ASK:
		talk_press(spark.now);
		break;
	case LOOK:
		handle(camera_state() == CAMERA_HELD ? USE : SHOT);
		break;
	case SETTINGS:
		settings_close(spark.ui);
		show_words();
		/* FALLTHROUGH */
	case HOME:
		if (settings.button)
			look();
		else
			ask(0);
		break;
	}
}

static void
blink(void)
{
	static const enum eyes frames[] = { HALF, SHUT, HALF, OPEN };

	set_eyes(frames[spark.blink], 0);
	/* set_eyes() starts the sequence again. */
	spark.blink_at = spark.now + 45;
}

static void
blink_step(void)
{
	const unsigned int at = spark.blink;

	blink();
	if (at == 3) {
		/* Now and then a look at one of the slots. */
		if (spark.page == HOME) {
			static const int8_t side[] = { 0, 0, -12, 12, 0, 8 };

			gaze(side[random_below(COUNT(side))], 0);
		}
		spark.blink_at = spark.now + 1600 + random_below(2600);
		return;
	}
	spark.blink = at + 1;
}

static void
ring_step(void)
{
	/* The picture stops together with the speech. show_mood() continues. */
	if (spark.page == ASK && spark.mood == MOOD_WAITS) {
		spark.ring_at = NEVER;
		return;
	}
	spark.ring = (spark.ring + 1) % COUNT(rings);
	one_of(rings, COUNT(rings), spark.ring);
	/* Nobody sees the motion while the screen is dark. */
	spark.ring_at = spark.asleep ? spark.now + 2000 :
	    spark.now + (spark.page == ASK && spark.mood == MOOD_THINKS ? 60 :
	    180);
}

static void
on_signal(void *cookie, const char *name)
{
	size_t i;

	(void)cookie;
	/* The runner calls program_work() directly after the input. */
	for (i = 0; i < COUNT(signals); i++)
		if (strcmp(name, signals[i]) == 0 &&
		    spark.queued < COUNT(spark.queue))
			spark.queue[spark.queued++] = (enum event)i;
}

static void
look_around(void)
{
	spark.real = talk_ready();
}

/* The face follows the conversation. */
static void
show_mood(void)
{
	const enum mood mood = talk_mood();

	if (mood == spark.mood)
		return;
	if (spark.mood == MOOD_WAITS)
		spark.ring_at = spark.now;
	spark.mood = mood;
	visible(N(wave), mood == MOOD_LISTENS || mood == MOOD_SPEAKS);
	visible(N(waveStill), mood == MOOD_WAITS);
	visible(N(face), mood != MOOD_LISTENS && mood != MOOD_SPEAKS &&
	    mood != MOOD_WAITS);
	gaze(0, mood == MOOD_THINKS ? -6 : 0);
	set_eyes(mood == MOOD_HAPPY ? HAPPY : mood == MOOD_SAD ? HALF : OPEN,
	    mood == MOOD_HAPPY || mood == MOOD_SAD ? 2500 : 1200);
}

static void
show_wifi(void)
{
	wifi_status();
	look_around();
	visible(N(wifiOn), wifi.connected);
	visible(N(wifiOff), !wifi.connected);
	spark.wifi_at = spark.now + 10000;
}

/* Turn the light of the panel off after a time without a touch. */
static void
sleep_step(void)
{
	const uint64_t limit = settings_sleep_ms();

	if (spark.asleep || limit == 0 || spark.now < spark.touched_at + limit)
		return;
	if (spark.page == LOOK ||
	    (spark.page == ASK && (spark.mood == MOOD_LISTENS ||
	    spark.mood == MOOD_SPEAKS || spark.mood == MOOD_WAITS ||
	    spark.mood == MOOD_THINKS))) {
		spark.touched_at = spark.now;
		return;
	}
	spark.asleep = device_brightness(0) == 0;
	spark.touched_at = spark.now;
}

/* The other pages cover the status, and nobody sees it on a dark screen. */
static int
status_shows(void)
{
	return !spark.asleep && (spark.page == HOME || spark.page == ASK);
}

/* The runner gives each touch here first. Return 1 to keep it. */
int
program_pointer(enum eqml_phase phase, int32_t x, int32_t y, uint64_t now)
{
	spark.now = spark.touched_at = now;
	if (spark.asleep) {
		spark.asleep = 0;
		spark.waking = 1;
		(void)device_brightness(settings.brightness);
	}
	/* The touch that wakes the screen does nothing else. */
	if (spark.waking) {
		if (phase == EQML_UP || phase == EQML_CANCEL)
			spark.waking = 0;
		return 1;
	}
	if (spark.page == ASK) {
		if (talk_pointer(phase, x, y, now)) {
			settle();
			talk_close(spark.ui);
		}
		return 1;
	}
	if (spark.page != SETTINGS)
		return 0;
	if (settings_pointer(phase, x, y, now)) {
		show_words();
		settle();
		show_wifi();
		look_at_slots();
		settings_close(spark.ui);
	}
	return 1;
}

int
program_command(int argc, char **argv)
{
	return argc == 3 && strcmp(argv[1], "--say") == 0 ? say_main(argv[2]) : -1;
}

int
program_start(struct eqml_ui *ui)
{
	spark.ui = ui;
	spark.noise = 20261223;
	spark.ring_at = spark.blink_at = 0;
	spark.button = device_button();
	/* A password can be in the memory, so write no core file. */
	(void)setrlimit(RLIMIT_CORE, &(struct rlimit){ 0, 0 });
	/* Spark can end before it reads all of its input. */
	(void)signal(SIGPIPE, SIG_IGN);
	settings_load();
	show_words();
	eqml_ui_set_signal_handler(ui, on_signal, NULL);
	return camera_start(ui);
}

int
program_wait(struct pollfd *pfd, uint64_t now)
{
	const uint64_t due[] = { spark.ring_at, spark.blink_at,
	    spark.page == HOME && !spark.asleep ? spark.slots_at : NEVER,
	    /* The settings look at the network by themselves. */
	    spark.page == SETTINGS || spark.page == ASK ? NEVER :
	    spark.wifi_at,
	    spark.asleep || settings_sleep_ms() == 0 ? NEVER :
	    spark.touched_at + settings_sleep_ms() };
	int timeout = camera_wait(&pfd[0], now);
	int other = spark.page == SETTINGS ? settings_wait(now) :
	    spark.page == ASK ? talk_wait(&pfd[0], now) : wifi_wait(now);
	size_t i;

	pfd[1].fd = spark.button;

	if (timeout < 0 || (other >= 0 && other < timeout))
		timeout = other;
	other = status_shows() ? status_wait(now) : -1;
	if (timeout < 0 || (other >= 0 && other < timeout))
		timeout = other;

	if (spark.queued != 0)
		return 0;
	for (i = 0; i < COUNT(due); i++) {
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
program_work(struct eqml_ui *ui, const struct pollfd *pfd, uint64_t now)
{
	unsigned int i;
	int changed;

	spark.now = now;
	changed = camera_work(ui, pfd, now);
	if (changed == -1)
		return -1;
	if (status_shows()) {
		const int drawn = status_work(ui, now);

		if (drawn == -1)
			return -1;
		changed |= drawn;
	}
	if (spark.touched_at == 0)
		spark.touched_at = now;
	if (pfd[1].revents != 0 && spark.button != -1) {
		if (device_button_pressed(spark.button))
			press();
		changed = 1;
	}
	if (spark.page == SETTINGS) {
		const int drawn = settings_work(ui, now);

		if (drawn == -1)
			return -1;
		changed |= drawn;
	} else if (spark.page == ASK) {
		const int drawn = talk_work(ui, pfd, now);

		if (drawn == -1)
			return -1;
		changed |= drawn;
		show_mood();
	} else {
		(void)wifi_work(now);
		if (now >= spark.wifi_at) {
			show_wifi();
			changed = 1;
		}
	}
	sleep_step();
	changed |= spark.queued != 0;
	for (i = 0; i < spark.queued; i++)
		handle(spark.queue[i]);
	spark.queued = 0;
	if (spark.page == HOME && !spark.asleep && now >= spark.slots_at) {
		look_at_slots();
		changed = 1;
	}
	if (now >= spark.blink_at) {
		blink_step();
		changed = 1;
	}
	if (now >= spark.ring_at) {
		ring_step();
		changed = 1;
	}
	return spark.error ? -1 : changed;
}

void
program_stop(void)
{
	wifi_stop();
	talk_stop();
	/* The panel keeps its brightness for the next program. */
	if (spark.asleep)
		(void)device_brightness(settings.brightness);
	camera_stop();
}
