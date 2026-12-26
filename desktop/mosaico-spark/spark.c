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
#include "mosaico-spark.h"
#include "motion.h"
#include "say.h"
#include "settings.h"
#include "slots.h"
#include "spark.h"
#include "status.h"
#include "talk.h"
#include "wifi.h"

#define N(name) eqml_spark_node_##name
#define P(name) eqml_spark_property_##name
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define NEVER UINT64_MAX

#define SLOTS_MS 3000
#define SPEECH_MS 4000		/* for a remark about a motion */
#define REST_BRIGHTNESS 20	/* percent, for the clock */
#define DARK_POLL_MS 300	/* of the motion, while nobody looks */
#define TALK_TOP 280	/* of the conversation */

enum page { HOME, LOOK, SETTINGS, ASK };
enum eyes { OPEN, HALF, SHUT, HAPPY, DIZZY };
enum speech { HELLO, FREE, MOVED, SPINNING, PEEK, DEAF };
enum light { AWAKE, RESTING, DARK };
enum event { TALK, TAP_LEFT, TAP_RIGHT, FREE_LEFT, FREE_RIGHT, CLOSE, SHOT, RETAKE, USE, POKE, CONFIGURE };

/* In the order of enum event. */
static const char *const signals[] = { "talk", "tapLeft", "tapRight",
	"freeLeft", "freeRight", "closePage", "shot", "retake", "use", "poke", "settings" };
static const size_t pages[] = { N(homePage), N(lookPage), 0, N(talkPage) };
static const size_t rings[] = { N(ring0), N(ring1), N(ring2), N(ring3) };
static const size_t eyes[] = { N(eyesOpen), N(eyesHalf), N(eyesShut),
	N(eyesHappy), N(eyesDizzy) };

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
	uint64_t motion_at, spin_until, hello_at;
	struct look look;
	enum light light;
	int covered;		/* the screen is on the table */
	int off;		/* the button made it dark */
	int waking, real, button;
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
	static const size_t speeches[] = { N(sayHello), N(sayFree),
	    N(sayMoved), N(sayDizzy), N(sayPeek), N(sayDeaf) };

	spark.hello_at = what == MOVED || what == SPINNING || what == PEEK ?
	    spark.now + SPEECH_MS : NEVER;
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
		if (pages[i] != 0)
			visible(pages[i], i == page);
	visible(N(stage), with_ring);
	visible(N(slots), with_ring);
	visible(N(wave), 0);
	visible(N(waveStill), 0);
	visible(N(face), 1);
	if (with_ring) {
		spark.ring_at = spark.now;
		spark.look = (struct look){ 0, 0 };
		gaze(0, 0);
		set_eyes(OPEN, 1800);
	} else {
		spark.ring_at = spark.blink_at = NEVER;
	}
	/* The settings have their own pages. */
	if (page != SETTINGS) {
		const int32_t to = page == ASK ? TALK_TOP : 0;

		move(pages[page], EQML_AXIS_Y, to + 24, 0, EQML_LINEAR);
		move(pages[page], EQML_AXIS_Y, to, 320, EQML_OUT_CUBIC);
	}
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
	settings_open(spark.ui, page, spark.now);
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
	talk_open(photo, settings.microphone);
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

		if (status_slot(spark.ui, side, port, port_live(side,
		    port, module)) == -1)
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

/* Dark, or the clock on a black page with less light. */
static void
rest(enum light light)
{
	if (spark.light == light || device_brightness(light == DARK ? 0 :
	    settings.brightness < REST_BRIGHTNESS ? settings.brightness :
	    REST_BRIGHTNESS) == -1)
		return;
	spark.light = light;
	device_radio_sleep(1);
	status_rest(light == RESTING);
	(void)eqml_ui_set_int(spark.ui, P(resting), light == RESTING);
}

static void
wake(void)
{
	spark.touched_at = spark.now;
	if (spark.light == AWAKE)
		return;
	if (spark.light == RESTING) {
		status_rest(0);
		(void)eqml_ui_set_int(spark.ui, P(resting), 0);
	}
	spark.light = AWAKE;
	spark.off = 0;
	device_radio_sleep(0);
	(void)device_brightness(settings.brightness);
	if (spark.page == HOME || spark.page == ASK)
		spark.ring_at = spark.blink_at = spark.now;
}

/* The camera or a conversation needs the screen. */
static int
busy(void)
{
	return spark.page == LOOK ||
	    (spark.page == ASK && (spark.mood == MOOD_LISTENS ||
	    spark.mood == MOOD_SPEAKS || spark.mood == MOOD_WAITS ||
	    spark.mood == MOOD_THINKS));
}

/* The orange button does the next step of its job on each page. */
static void
press(void)
{
	if (settings.button == JOB_SCREEN && !busy()) {
		/* The clock is also a screen that is on. */
		if (spark.light == DARK) {
			wake();
		} else {
			rest(DARK);
			spark.off = spark.light == DARK;
		}
		return;
	}
	wake();
	switch (spark.page) {
	case ASK:
		talk_press(spark.now);
		break;
	case LOOK:
		handle(camera_state() == CAMERA_HELD ? USE : SHOT);
		break;
	case SETTINGS:
		settings_close(spark.ui);
		/* FALLTHROUGH */
	case HOME:
		if (settings.button == JOB_PICTURE)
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
		if (spark.page == HOME && spark.look.x == 0 &&
		    spark.look.y == 0) {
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
	spark.ring_at = spark.now + ((spark.page == ASK &&
	    spark.mood == MOOD_THINKS) || spark.now < spark.spin_until ? 60 :
	    180);
}

static void
on_signal(void *cookie, const char *name)
{
	size_t i;

	(void)cookie;
	if (settings_signal(spark.ui, name, spark.now) ||
	    talk_signal(spark.ui, name, spark.now))
		return;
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

/* When the screen rests next, or when it looks again if the clock can stay. */
static uint64_t
rest_at(void)
{
	const uint64_t limit = settings_sleep_ms();

	return spark.light == DARK ? NEVER : spark.light == RESTING ?
	    spark.touched_at + 60000 : limit == 0 ? NEVER :
	    spark.touched_at + limit;
}

/* Let the screen rest after a time without a touch. */
static int
sleep_step(void)
{
	if (spark.now < rest_at())
		return 0;
	spark.touched_at = spark.now;
	if (busy())
		return 0;
	rest(!spark.covered && status_may_rest() ? RESTING : DARK);
	return 1;
}

/* Spark notices what the hand does with the board. */
static void
react(enum motion motion)
{
	if (motion == MOTION_NONE)
		return;
	if (motion == MOTION_FACE_DOWN) {
		spark.covered = 1;
		if (!busy())
			rest(DARK);
		return;
	}
	/* In a bag nobody can see the screen. */
	if (spark.covered && motion != MOTION_FACE_UP)
		return;
	spark.covered = 0;
	/* The press itself moves the board. */
	if (spark.off)
		return;
	wake();
	if (spark.page != HOME)
		return;
	set_eyes(motion == MOTION_SHAKEN ? DIZZY : HAPPY,
	    motion == MOTION_SHAKEN ? 2500 : 1200);
	say(motion == MOTION_SHAKEN ? SPINNING : motion == MOTION_PICKED ?
	    MOVED : PEEK);
	if (motion == MOTION_SHAKEN)
		spark.spin_until = spark.now + 2500;
}

/* Return 1 if the picture changes. */
static int
feel(void)
{
	enum motion motion;
	struct look look;
	int sample[3];

	/* Without a sensor look again later: it needs time after the start. */
	if (device_motion(sample) == -1) {
		spark.motion_at = spark.now + 5000;
		return 0;
	}
	spark.motion_at = spark.now + (spark.light == AWAKE &&
	    spark.page == HOME ? MOTION_MS : DARK_POLL_MS);
	motion = motion_step(sample, spark.now, &look);
	react(motion);
	if (spark.light != AWAKE || spark.page != HOME ||
	    (look.x == spark.look.x && look.y == spark.look.y))
		return motion != MOTION_NONE;
	spark.look = look;
	gaze(look.x, look.y);
	return 1;
}

/* The other pages cover the status, and nobody sees it on a dark screen. */
static int
status_shows(void)
{
	return spark.light == RESTING || (spark.light == AWAKE &&
	    (spark.page == HOME || spark.page == ASK));
}

/* The runner gives each touch here first. */
int
program_pointer(enum eqml_phase phase, int32_t x, int32_t y, uint64_t now)
{
	(void)x;
	(void)y;
	spark.now = spark.touched_at = now;
	if (spark.light != AWAKE) {
		spark.waking = 1;
		wake();
	}
	/* The touch that wakes the screen does nothing else. */
	if (spark.waking) {
		if (phase == EQML_UP || phase == EQML_CANCEL)
			spark.waking = 0;
		return 1;
	}
	/* The log must not show the keys of a password, nor a conversation. */
	return spark.page == SETTINGS || spark.page == ASK ? 2 : 0;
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
	spark.hello_at = NEVER;
	spark.button = device_button();
	/* A password can be in the memory, so write no core file. */
	(void)setrlimit(RLIMIT_CORE, &(struct rlimit){ 0, 0 });
	/* Spark can end before it reads all of its input. */
	(void)signal(SIGPIPE, SIG_IGN);
	settings_load();
	/* The last program can have ended while the screen was dark. */
	device_radio_sleep(0);
	slot_reset_pins();
	/* A small movement of a finger is still a touch here: 2 mm. */
	eqml_ui_set_drag_distance(ui, 24);
	if (eqml_ui_retranslate(ui) == -1)
		return -1;
	eqml_ui_set_signal_handler(ui, on_signal, NULL);
	return camera_start(ui);
}

int
program_wait(struct pollfd *pfd, uint64_t now)
{
	const int awake = spark.light == AWAKE;
	const uint64_t due[] = { awake ? spark.ring_at : NEVER,
	    awake ? spark.blink_at : NEVER, awake ? spark.hello_at : NEVER,
	    settings.motion ? spark.motion_at : NEVER,
	    spark.page == HOME && awake ? spark.slots_at : NEVER,
	    /* The settings look at the network by themselves. */
	    spark.page == SETTINGS || spark.page == ASK ? NEVER :
	    spark.wifi_at, rest_at() };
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
		if (settings_left()) {
			settle();
			show_wifi();
			look_at_slots();
			settings_close(ui);
			changed = 1;
		}
	} else if (spark.page == ASK) {
		const int drawn = talk_work(ui, pfd, now);

		if (drawn == -1)
			return -1;
		changed |= drawn;
		if (talk_left()) {
			settle();
			talk_close(ui);
			changed = 1;
		} else {
			show_mood();
		}
	} else {
		(void)wifi_work(now);
		if (now >= spark.wifi_at) {
			show_wifi();
			changed = 1;
		}
	}
	if (settings.motion && now >= spark.motion_at)
		changed |= feel();
	changed |= sleep_step();
	changed |= spark.queued != 0;
	for (i = 0; i < spark.queued; i++)
		handle(spark.queue[i]);
	spark.queued = 0;
	/* Nobody sees the other parts now. */
	if (spark.light != AWAKE)
		return spark.error ? -1 : changed;
	if (spark.page == HOME && now >= spark.slots_at) {
		look_at_slots();
		changed = 1;
	}
	if (now >= spark.hello_at) {
		if (spark.page == HOME)
			say(HELLO);
		spark.hello_at = NEVER;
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
	slot_close(spark.ui);
	/* The panel and the radio keep their state for the next program. */
	if (spark.light != AWAKE) {
		(void)device_brightness(settings.brightness);
		device_radio_sleep(0);
	}
	camera_stop();
}
