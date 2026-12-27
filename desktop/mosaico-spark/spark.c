/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * Spark, the companion on the screen of ESP-Mosaico: the main page, the camera
 * and the orange button. talk.c has the questions, settings.c the lists.
 */

#include <sys/types.h>
#include <sys/resource.h>

#include <errno.h>
#include <signal.h>
#include <string.h>

#include "camera.h"
#include "device.h"
#include "mosaico-spark.h"
#include "motion.h"
#include "say.h"
#include "settings.h"
#include "slots.h"
#include "sound.h"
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
#define NAP_WOKEN_MS 1200	/* the event of the wakeup comes in this time */
#define DARK_POLL_MS 300	/* of the motion, while nobody looks */
#define NAP_MS 60000		/* dark, before the whole board sleeps */
#define NAP_AGAIN_MS 5000	/* for a look at the battery */
#define NAP_BUSY_MS 300000
#define NAP_SECONDS 900
#define TALK_TOP 280	/* of the conversation */
#define RING_TOP 54	/* of the ring */
#define CARD_TOP 14	/* of the card about the power, and outside: */
#define CARD_AWAY (-130)
#define CARD_MS 2800
#define FADE_MS 24	/* for one of the steps of the light */
#define FADE_STEPS 8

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
	uint64_t motion_at, spin_until, hello_at, land_at, card_at, fade_at;
	uint64_t nap_at, woken_until;
	struct look look;
	enum light light;
	int covered;		/* the screen is on the table */
	int off;		/* the button made it dark */
	int waking, real, button, started;
	int shines, from, to, step;	/* the light of the panel, percent */
	int talk_state;
	enum mood mood;
} spark = { .button = -1, .land_at = NEVER, .card_at = NEVER,
    .fade_at = NEVER, .nap_at = NEVER };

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

/* The ring goes up, and ring_lands() drops it. */
static void
hop(int32_t height)
{
	move(N(ring), EQML_AXIS_Y, RING_TOP - height, 130, EQML_OUT_QUAD);
	spark.land_at = spark.now + 130;
}

static void
ring_lands(void)
{
	spark.land_at = NEVER;
	move(N(ring), EQML_AXIS_Y, RING_TOP, 380, EQML_OUT_BOUNCE);
}

static void
glide(size_t node, enum eqml_axis axis, int32_t from, int32_t to, uint32_t ms,
    enum eqml_easing easing)
{
	move(node, axis, from, 0, EQML_LINEAR);
	move(node, axis, to, ms, easing);
}

/* The parts of the main page come from their sides. */
static void
arrive(uint32_t ms)
{
	glide(N(leftSlot), EQML_AXIS_X, -72, -12, ms, EQML_OUT_BACK);
	glide(N(rightSlot), EQML_AXIS_X, 480, 420, ms, EQML_OUT_BACK);
	glide(N(talkButton), EQML_AXIS_Y, 480, 390, ms + 60, EQML_OUT_BACK);
	glide(N(ring), EQML_AXIS_Y, RING_TOP + 40, RING_TOP, ms, EQML_OUT_BACK);
	spark.land_at = NEVER;
}

/* The card about the power comes from the top for a moment, over each page. */
static void
show_card(void)
{
	visible(N(powerCard), 1);
	glide(N(powerCard), EQML_AXIS_Y, CARD_AWAY, CARD_TOP, 420,
	    EQML_OUT_BACK);
	spark.card_at = spark.now + CARD_MS;
}

static void
card_step(void)
{
	if (eqml_ui_coordinate(spark.ui, N(powerCard), EQML_AXIS_Y) ==
	    CARD_AWAY) {
		visible(N(powerCard), 0);
		spark.card_at = NEVER;
		return;
	}
	move(N(powerCard), EQML_AXIS_Y, CARD_AWAY, 260, EQML_IN_CUBIC);
	spark.card_at = spark.now + 300;
}

static void
say(enum speech what)
{
	static const size_t speeches[] = { N(sayHello), N(sayFree),
	    N(sayMoved), N(sayDizzy), N(sayPeek), N(sayDeaf) };

	spark.hello_at = what == MOVED || what == SPINNING || what == PEEK ?
	    spark.now + SPEECH_MS : NEVER;
	one_of(speeches, COUNT(speeches), what);
	glide(N(speech), EQML_AXIS_Y, 16, 0, 340, EQML_OUT_CUBIC);
}

static void
go(enum page page)
{
	const int with_ring = page == HOME || page == ASK;
	const int had_ring = spark.page == HOME || spark.page == ASK;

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

		glide(pages[page], EQML_AXIS_Y, to + (page == ASK ? 90 : 24),
		    to, 320, EQML_OUT_CUBIC);
	}
	if (with_ring && !had_ring)
		arrive(380);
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
	sound_play(SOUND_FAIL);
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
	spark.talk_state = 0;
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
	sound_play(SOUND_FREE);
	glide(tab, EQML_AXIS_X, side == SIDE_LEFT ? -72 : 480,
	    side == SIDE_LEFT ? -12 : 420, 420, EQML_OUT_BACK);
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
			sound_play(SOUND_SHUTTER);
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
		if (spark.page == HOME) {
			sound_play(SOUND_BOOP);
			hop(16);
			set_eyes(HAPPY, 900);
		}
		break;
	}
}

/* Change the light of the panel in some steps. The first one comes at once, and
 * its error tells that the kernel cannot do this. */
static int
shine(int to)
{
	const int from = spark.light == AWAKE && spark.fade_at == NEVER ?
	    settings.brightness : spark.shines;

	if (device_brightness(from > 0 ? from : 1) == -1)
		return -1;
	spark.from = spark.shines = from;
	spark.to = to;
	spark.step = 0;
	spark.fade_at = spark.now;
	return 0;
}

static void
fade_step(void)
{
	spark.shines = spark.from + (spark.to - spark.from) * ++spark.step /
	    FADE_STEPS;
	(void)device_brightness(spark.shines);
	spark.fade_at = spark.step == FADE_STEPS ? NEVER : spark.now + FADE_MS;
}

/* Dark, or the clock on a black page with less light. */
static void
rest(enum light light)
{
	/* Behind the clock is the main page: do not show it on the way. */
	if (spark.light == RESTING && light == DARK) {
		if (device_brightness(0) == -1)
			return;
		spark.shines = 0;
		spark.fade_at = NEVER;
	} else if (spark.light == light || shine(light == DARK ? 0 :
	    settings.brightness < REST_BRIGHTNESS ? settings.brightness :
	    REST_BRIGHTNESS) == -1)
		return;
	spark.light = light;
	spark.nap_at = light == DARK ? spark.now + NAP_MS : NEVER;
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
	(void)shine(settings.brightness);
	spark.light = AWAKE;
	spark.nap_at = NEVER;
	spark.off = 0;
	device_radio_sleep(0);
	if (spark.page == HOME || spark.page == ASK)
		spark.ring_at = spark.blink_at = spark.now;
	/* Spark opens its eyes. */
	if (spark.page == HOME)
		set_eyes(SHUT, 220);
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
	/* This press has ended the sleep, and the screen is on. */
	if (spark.light == AWAKE && spark.now < spark.woken_until) {
		spark.woken_until = 0;
		return;
	}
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
			if (random_below(6) == 0)
				hop(6);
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

/* The other signals have a sound at the place that knows their result. */
static void
click(const char *name)
{
	static const struct {
		const char *name;
		enum sound sound;
	} clicks[] = {
		{ "settings", SOUND_OPEN }, { "openPage", SOUND_OPEN },
		{ "showPort", SOUND_OPEN }, { "tapLeft", SOUND_OPEN },
		{ "tapRight", SOUND_OPEN }, { "chooseNetwork", SOUND_OPEN },
		{ "join", SOUND_OPEN }, { "back", SOUND_BACK },
		{ "closePage", SOUND_BACK },
		{ "stopSpeech", SOUND_BACK }, { "type", SOUND_KEY },
		{ "erase", SOUND_KEY }, { "revealPassword", SOUND_KEY },
		{ "scan", SOUND_TAP }, { "answer", SOUND_TAP },
		{ "choose", SOUND_TAP }, { "light", SOUND_TAP },
		{ "retake", SOUND_TAP }
	};

	for (size_t i = 0; i < COUNT(clicks); i++)
		if (strcmp(name, clicks[i].name) == 0)
			sound_play(clicks[i].sound);
}

static void
on_signal(void *cookie, const char *name)
{
	size_t i;

	(void)cookie;
	click(name);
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
	if (mood == MOOD_THINKS)
		sound_play(SOUND_SEND);
	else if (mood == MOOD_HAPPY)
		sound_play(SOUND_ANSWER);
	else if (mood == MOOD_SAD)
		sound_play(SOUND_FAIL);
	if (mood == MOOD_HAPPY)
		hop(14);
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

/* The next part of a conversation comes from below. */
static void
show_talk(void)
{
	const int state = eqml_ui_int(spark.ui, P(talkState));

	if (state != spark.talk_state)
		glide(N(talkPage), EQML_AXIS_Y, TALK_TOP + 28, TALK_TOP, 260,
		    EQML_OUT_CUBIC);
	spark.talk_state = state;
}

static void
watch_power(void)
{
	const enum power_event event = status_power(spark.ui,
	    spark.light == AWAKE, spark.now);

	if (event == POWER_ERROR)
		spark.error = 1;
	if (event == POWER_SAME || event == POWER_ERROR)
		return;
	/* The microphone would hear it. */
	if (spark.page != ASK || talk_mood() != MOOD_LISTENS)
		sound_play(event == POWER_PLUGGED ? SOUND_PLUG :
		    event == POWER_UNPLUGGED ? SOUND_UNPLUG : SOUND_LOW);
	if (spark.covered || spark.off)
		return;
	wake();
	show_card();
	if (spark.page != HOME)
		return;
	set_eyes(event == POWER_PLUGGED ? HAPPY : HALF, 1800);
	if (event == POWER_PLUGGED) {
		hop(14);
		spark.spin_until = spark.now + 1800;
	}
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

/* On the battery the whole board sleeps while the screen is dark. A short touch
 * is over before the drivers work again, so the end of the sleep itself wakes the
 * screen, but not on the table. The event of the touch or the press can still come:
 * the driver of the touch controller looks once a second. */
static void
nap_step(void)
{
	struct power power;
	int woken;

	if (spark.now < spark.nap_at)
		return;
	spark.nap_at = spark.now + NAP_AGAIN_MS;
	/* A board without a gauge has no battery. */
	if (!settings.nap || status_battery(&power) || power.centivolts == 0 ||
	    busy() || spark.page == ASK || sound_wait() >= 0 ||
	    spark.fade_at != NEVER)
		return;
	/* Another program can have an open sound. */
	woken = device_nap(NAP_SECONDS, &spark.now);
	if (woken == -1) {
		spark.nap_at = errno == EBUSY ? spark.now + NAP_BUSY_MS : NEVER;
	} else if (woken && !spark.covered) {
		wake();
		spark.woken_until = spark.now + NAP_WOKEN_MS;
	}
	/* The charger can be there now. */
	status_power_again();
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
	sound_play(motion == MOTION_SHAKEN ? SOUND_DIZZY :
	    motion == MOTION_PICKED ? SOUND_HEY : SOUND_PEEK);
	if (motion != MOTION_SHAKEN)
		hop(12);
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
	if (spark.light != AWAKE || now < spark.woken_until) {
		spark.waking = 1;
		spark.woken_until = 0;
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
	    spark.wifi_at, rest_at(), spark.land_at, spark.card_at,
	    spark.fade_at, spark.nap_at };
	int timeout = camera_wait(&pfd[0], now);
	const int others[] = { spark.page == SETTINGS ? settings_wait(now) :
	    spark.page == ASK ? talk_wait(&pfd[0], now) : wifi_wait(now),
	    status_shows() ? status_wait(now) : -1, status_power_wait(now),
	    sound_wait() };
	size_t i;

	pfd[1].fd = spark.button;
	for (i = 0; i < COUNT(others); i++)
		if (others[i] >= 0 && (timeout < 0 || others[i] < timeout))
			timeout = others[i];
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
	/* The first picture is on the screen now. */
	if (!spark.started) {
		spark.started = 1;
		sound_play(SOUND_HELLO);
		arrive(620);
		say(HELLO);
		set_eyes(SHUT, 700);
	}
	sound_work();
	watch_power();
	if (now >= spark.fade_at)
		fade_step();
	if (now >= spark.land_at)
		ring_lands();
	if (now >= spark.card_at)
		card_step();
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
			/* The microphone is closed now. */
			sound_play(SOUND_BACK);
			changed = 1;
		} else {
			show_mood();
			show_talk();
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
	nap_step();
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
	sound_stop();
	wifi_stop();
	talk_stop();
	slot_close(spark.ui);
	/* The panel and the radio keep their state for the next program. */
	if (spark.light != AWAKE || spark.fade_at != NEVER) {
		(void)device_brightness(settings.brightness);
		device_radio_sleep(0);
	}
	camera_stop();
}
