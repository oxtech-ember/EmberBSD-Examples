/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/*
 * The mock-up of Spark. The pages, the camera, the touches, Wi-Fi and the
 * settings of the device are real. The modules, the voice, the vehicle data and
 * the answers come from this file.
 */

#include <sys/types.h>
#include <sys/resource.h>

#include <signal.h>
#include <string.h>

#include "camera.h"
#include "device.h"
#include "mosaico-spark.h"
#include "panel.h"
#include "say.h"
#include "settings.h"
#include "spark.h"
#include "status.h"
#include "talk.h"
#include "wifi.h"

#define N(name) eqml_spark_node_##name
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define SLOT_X 420		/* the right module in its slot */
#define NEVER UINT64_MAX

enum page { HOME, LISTEN, THINK, FINDING, LIVE, LOOK, SWAP, PROOF, PICK,
	SETTINGS, ASK };
enum module { NONE, OBD, METER, UART };
enum eyes { OPEN, HALF, SHUT, HAPPY };
enum speech { HELLO, SAY_OBD, SAY_METER, SAY_UART, NEED, DONE, SAY_OFF, PHOTO,
	DEAF };
enum event { TALK, STOP_TALK, CANCEL, LOOK_AT, SLOT, PICK_OBD, PICK_METER,
	PICK_UART, UNPLUG, CLOSE, SHOW_LIVE, SHOW_COIL, SHOT, RETAKE, USE,
	SWAPPED, ERASE_DOWN, ERASE_UP, LATER, POKE, CONFIGURE };

/* In the order of enum event. */
static const char *const signals[] = { "talk", "stopTalk", "cancel", "look",
	"slot", "pickObd", "pickMeter", "pickUart", "unplug", "closePage",
	"showLive", "showCoil", "shot", "retake", "use", "swapped", "eraseDown",
	"eraseUp", "later", "poke", "settings" };
static const size_t pages[] = { N(homePage), N(listenPage), N(thinkPage),
	N(findingPage), N(livePage), N(lookPage), N(swapPage), N(proofPage),
	N(pickPage), N(panelPage),
	N(panelPage) };
static const size_t rings[] = { N(ring0), N(ring1), N(ring2), N(ring3) };
static const size_t eyes[] = { N(eyesOpen), N(eyesHalf), N(eyesShut),
	N(eyesHappy) };
static const size_t speeches[] = { N(sayHello), N(sayObd), N(sayMeter),
	N(sayUart), N(sayNeed), N(sayDone), N(sayOff), N(sayPhoto), N(sayDeaf) };
static const size_t tabs[] = { N(tabNone), N(tabObd), N(tabMeter), N(tabUart) };
static const size_t words[] = { N(word0), N(word1), N(word2) };
static const size_t steps[2][3] = { { N(step0), N(step1), N(step2) },
	{ N(again0), N(again1), N(again1) } };
static const size_t step_count[2] = { 3, 2 };
static const size_t now_marks[] = { N(now0), N(now1), N(now2) };
static const size_t ok_marks[] = { N(ok0), N(ok1), N(ok2) };
static const size_t bars[] = { N(bar0), N(bar1), N(bar2), N(bar3) };
static const size_t digits[3][10] = {
	{ N(digit0v0), N(digit0v1), N(digit0v2), N(digit0v3), N(digit0v4),
	    N(digit0v5), N(digit0v6), N(digit0v7), N(digit0v8), N(digit0v9) },
	{ N(digit1v0), N(digit1v1), N(digit1v2), N(digit1v3), N(digit1v4),
	    N(digit1v5), N(digit1v6), N(digit1v7), N(digit1v8), N(digit1v9) },
	{ N(digit2v0), N(digit2v1), N(digit2v2), N(digit2v3), N(digit2v4),
	    N(digit2v5), N(digit2v6), N(digit2v7), N(digit2v8), N(digit2v9) }
};

static struct {
	struct eqml_ui *ui;
	enum page page;
	enum module module;
	enum event queue[8];
	unsigned int queued;
	int error;
	unsigned int ring, blink, step, again, coil;
	uint32_t noise;
	uint64_t now;
	uint64_t ring_at, blink_at, step_at, live_at, slot_at, erase_at, wifi_at, touched_at;
	int asleep, waking, real;
	enum mood mood;
} spark;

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
	one_of(speeches, COUNT(speeches), what);
	visible(N(savedNote), what == DONE && settings.learn);
	move(N(speech), EQML_AXIS_Y, 16, 0, EQML_LINEAR);
	move(N(speech), EQML_AXIS_Y, 0, 340, EQML_OUT_CUBIC);
}

static void
go(enum page page)
{
	const int with_ring = page == HOME || page == LISTEN || page == THINK ||
	    page == ASK;

	if (spark.page == LOOK && page != LOOK)
		camera_show(0);
	spark.page = page;
	spark.step_at = spark.live_at = spark.erase_at = NEVER;
	for (size_t i = 0; i < COUNT(pages); i++)
		if (pages[i] != pages[page])
			visible(pages[i], 0);
	visible(pages[page], 1);
	/* The real Spark has no demo modules. */
	visible(N(demoMark), !spark.real || spark.module != NONE);
	visible(N(stage), with_ring);
	visible(N(eraseItem), settings.erase_rule != 2);
	visible(N(slots), with_ring);
	visible(N(wave), page == LISTEN);
	visible(N(waveStill), 0);
	visible(N(face), page != LISTEN);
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
listen(void)
{
	size_t i;

	go(LISTEN);
	for (i = 0; i < COUNT(words); i++)
		visible(words[i], 0);
	visible(N(listenHint), 1);
	spark.step = 0;
	spark.step_at = spark.now + 1300;
}

static void
think(unsigned int again)
{
	size_t i;

	go(THINK);
	spark.again = again;
	visible(N(thinkTitle), !again);
	visible(N(thinkAgain), again != 0);
	for (i = 0; i < 3; i++) {
		visible(steps[0][i], 0);
		visible(steps[1][i], 0);
		visible(now_marks[i], 0);
		visible(ok_marks[i], 0);
	}
	spark.step = 0;
	spark.step_at = spark.now + 500;
}

static void
heard(void)
{
	if (spark.module == OBD) {
		think(0);
		return;
	}
	go(HOME);
	say(NEED);
	gaze(12, 2);
}

/* The tools show what Spark uses: the module moves in its slot. */
static void
think_step(void)
{
	const unsigned int count = (unsigned int)step_count[spark.again];

	if (spark.step > count) {
		go(spark.again ? PROOF : FINDING);
		return;
	}
	if (spark.step > 0) {
		visible(now_marks[spark.step - 1], 0);
		visible(ok_marks[spark.step - 1], 1);
	}
	if (spark.step == count) {
		move(N(rightSlot), EQML_AXIS_X, SLOT_X, 200, EQML_OUT_CUBIC);
		gaze(0, 0);
		spark.step++;
		spark.step_at = spark.now + 700;
		return;
	}
	visible(steps[spark.again][spark.step], 1);
	visible(now_marks[spark.step], 1);
	if (spark.step + 1 < count) {
		gaze(12, 0);
		move(N(rightSlot), EQML_AXIS_X, SLOT_X - 8, 240, EQML_OUT_BACK);
	} else {
		/* The knowledge base is not in a slot: Spark looks up. */
		gaze(-4, -12);
		move(N(rightSlot), EQML_AXIS_X, SLOT_X, 240, EQML_OUT_CUBIC);
	}
	spark.step++;
	spark.step_at = spark.now + 1500;
}

static void
listen_step(void)
{
	if (spark.step == COUNT(words)) {
		heard();
		return;
	}
	visible(N(listenHint), 0);
	visible(words[spark.step], 1);
	spark.step_at = spark.now + (spark.step == 2 ? 1500 : 650);
	spark.step++;
}

/* An engine at idle speed. The third cylinder loses strokes. */
static void
live_step(void)
{
	const unsigned int lost = random_below(3) == 0;
	const unsigned int rpm = 758 + random_below(24) - lost * 47;
	size_t i;

	one_of(digits[0], 10, rpm / 100);
	one_of(digits[1], 10, rpm / 10 % 10);
	one_of(digits[2], 10, rpm % 10);
	for (i = 0; i < COUNT(bars); i++)
		move(bars[i], EQML_AXIS_Y, 246 + (int32_t)random_below(9) +
		    (i == 2 ? 22 + (int32_t)lost * 52 : 0), 200, EQML_IN_OUT_SINE);
	spark.live_at = spark.now + 240;
}

static void
look(int coil)
{
	go(LOOK);
	spark.coil = coil != 0;
	visible(N(aimCoil), coil);
	visible(N(aimAny), !coil);
	visible(N(aimButtons), 1);
	visible(N(useButtons), 0);
	camera_show(1);
}

static void
ask_real(int photo)
{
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

static void
take_photo(void)
{
	talk_drop_photo();
	if (spark.coil) {
		go(SWAP);
		return;
	}
	go(HOME);
	say(PHOTO);
	set_eyes(HAPPY, 1200);
}

static void
plug(enum module module)
{
	go(HOME);
	spark.module = module;
	one_of(tabs, COUNT(tabs), module);
	/* The module comes from the side of its real connector. */
	move(N(rightSlot), EQML_AXIS_X, 480, 0, EQML_LINEAR);
	move(N(rightSlot), EQML_AXIS_X, SLOT_X, 560, EQML_OUT_BACK);
	say(module == OBD ? SAY_OBD : module == METER ? SAY_METER : SAY_UART);
	gaze(12, 0);
	set_eyes(HAPPY, 1300);
}

static void
unplug(void)
{
	go(HOME);
	spark.module = NONE;
	say(SAY_OFF);
	gaze(12, 0);
	move(N(rightSlot), EQML_AXIS_X, 480, 260, EQML_IN_CUBIC);
	spark.slot_at = spark.now + 300;
}

static void
finish(void)
{
	go(HOME);
	say(DONE);
	set_eyes(HAPPY, 3000);
}

static void
handle(enum event event)
{
	uint32_t hold;

	switch (event) {
	case TALK:
		if (spark.page != HOME)
			break;
		if (spark.real && spark.module == NONE) {
			ask_real(0);
			break;
		}
		if (settings.microphone) {
			listen();
		} else {
			say(DEAF);
			set_eyes(SHUT, 1200);
		}
		break;
	case STOP_TALK:
		heard();
		break;
	case CANCEL:
		go(HOME);
		say(HELLO);
		break;
	case LOOK_AT:
		if (spark.page != HOME)
			break;
		if (settings.camera) {
			look(0);
		} else {
			say(DEAF);
			set_eyes(SHUT, 1200);
		}
		break;
	case SLOT:
		if (spark.page != HOME)
			break;
		go(PICK);
		visible(N(unplugRow), spark.module != NONE);
		break;
	case PICK_OBD:
		plug(OBD);
		break;
	case PICK_METER:
		plug(METER);
		break;
	case PICK_UART:
		plug(UART);
		break;
	case UNPLUG:
		unplug();
		break;
	case CLOSE:
		talk_drop_photo();
		go(spark.page == LIVE || (spark.page == LOOK && spark.coil) ?
		    FINDING : HOME);
		break;
	case SHOW_LIVE:
		go(LIVE);
		live_step();
		break;
	case SHOW_COIL:
		/* Without its eyes Spark goes directly to the test. */
		if (settings.camera)
			look(1);
		else
			go(SWAP);
		break;
	case SHOT:
		if (camera_state() == CAMERA_FAILED) {
			/* The scenario continues without a camera. */
			if (spark.real && spark.module == NONE)
				go(HOME);
			else
				take_photo();
		} else if (camera_state() == CAMERA_LIVE) {
			/* Only the real Spark needs the file. */
			camera_shoot(spark.real && spark.module == NONE ?
			    talk_new_photo() : NULL);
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
		if (camera_state() == CAMERA_SHOOTS)
			break;
		if (spark.real && spark.module == NONE && !spark.coil)
			ask_real(1);
		else
			take_photo();
		break;
	case SWAPPED:
		think(1);
		break;
	case ERASE_DOWN:
		/* With the rule "self" a short touch is enough. */
		hold = settings.erase_rule == 0 ? 60 : 1300;
		move(N(eraseLine), EQML_AXIS_X, 0, hold, EQML_LINEAR);
		spark.erase_at = spark.now + hold;
		break;
	case ERASE_UP:
		if (spark.erase_at != NEVER)
			move(N(eraseLine), EQML_AXIS_X, -480, 220,
			    EQML_OUT_CUBIC);
		spark.erase_at = NEVER;
		break;
	case LATER:
		finish();
		break;
	case CONFIGURE:
		if (spark.page != HOME)
			break;
		if (settings_open(spark.now) == -1)
			break;
		if (panel_from(spark.ui, 0) == -1)
			spark.error = 1;
		go(SETTINGS);
		break;
	case POKE:
		if (spark.page == HOME)
			set_eyes(HAPPY, 900);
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
	    spark.now + (spark.page == THINK || (spark.page == ASK &&
	    spark.mood == MOOD_THINKS) ? 60 :
	    spark.page == LISTEN ? 100 : 180);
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
	const int real = talk_ready();

	if (real != spark.real) {
		spark.real = real;
		visible(N(demoMark), !real || spark.module != NONE);
	}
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
	if (spark.page == LISTEN || spark.page == THINK || spark.page == LOOK ||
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
	return !spark.asleep && (spark.page == HOME || spark.page == LISTEN ||
	    spark.page == THINK || spark.page == ASK);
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
			go(HOME);
			say(HELLO);
			talk_close(spark.ui);
		}
		return 1;
	}
	if (spark.page != SETTINGS)
		return 0;
	if (settings_pointer(phase, x, y, now)) {
		go(HOME);
		show_wifi();
		say(spark.module == NONE ? HELLO : spark.module == OBD ?
		    SAY_OBD : spark.module == METER ? SAY_METER : SAY_UART);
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
	spark.step_at = spark.live_at = spark.slot_at = spark.erase_at = NEVER;
	/* A password can be in the memory, so write no core file. */
	(void)setrlimit(RLIMIT_CORE, &(struct rlimit){ 0, 0 });
	/* Spark can end before it reads all of its input. */
	(void)signal(SIGPIPE, SIG_IGN);
	settings_load();
	eqml_ui_set_signal_handler(ui, on_signal, NULL);
	return camera_start(ui);
}

int
program_wait(struct pollfd *pfd, uint64_t now)
{
	const uint64_t due[] = { spark.ring_at, spark.blink_at, spark.step_at,
	    spark.live_at, spark.slot_at, spark.erase_at,
	    /* The settings look at the network by themselves. */
	    spark.page == SETTINGS || spark.page == ASK ? NEVER :
	    spark.wifi_at,
	    spark.asleep || settings_sleep_ms() == 0 ? NEVER :
	    spark.touched_at + settings_sleep_ms() };
	int timeout = camera_wait(pfd, now);
	int other = spark.page == SETTINGS ? settings_wait(now) :
	    spark.page == ASK ? talk_wait(pfd, now) : wifi_wait(now);
	size_t i;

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
	if (now >= spark.erase_at) {
		spark.erase_at = NEVER;
		move(N(eraseLine), EQML_AXIS_X, -480, 0, EQML_LINEAR);
		finish();
		changed = 1;
	}
	if (now >= spark.slot_at) {
		spark.slot_at = NEVER;
		one_of(tabs, COUNT(tabs), spark.module);
		move(N(rightSlot), EQML_AXIS_X, SLOT_X, 300, EQML_OUT_CUBIC);
		changed = 1;
	}
	if (now >= spark.step_at) {
		if (spark.page == LISTEN)
			listen_step();
		else
			think_step();
		changed = 1;
	}
	if (now >= spark.live_at) {
		live_step();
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
