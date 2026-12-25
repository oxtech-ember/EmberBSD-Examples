/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "device.h"
#include "translate.h"
#include "panel.h"
#include "say.h"
#include "settings.h"
#include "talk.h"

#ifndef TALK_PROGRAM
#define TALK_PROGRAM "/usr/bin/agent-lua"
#define TALK_SCRIPT "/usr/share/spark/companion.lua"
#define TALK_CONFIG "/etc/spark/agent.json"
#define TALK_KEY "/etc/spark/key"
/* companion.lua keeps the last questions here, too. */
#define TALK_DIRECTORY "/var/run/spark"
#define TALK_VOICE TALK_DIRECTORY "/voice.raw"
#define TALK_PHOTO TALK_DIRECTORY "/photo.jpg"
#endif
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define NEVER UINT64_MAX
#define LEFT 28
#define WIDE 424
#define LINE 26
#define ANSWER_TOP 314
#define BUTTONS 414
#define RATE 16000		/* bytes of mu-law sound per second */
#define LONGEST (10 * RATE)
#define SHORTEST (RATE / 2)
#define BLOCK 1024		/* 64 ms */
#define LIMIT_MS 90000		/* for one answer */
#define SLIP 24
#define LOOK_MS 200		/* at the state of the speech */
#define TRAFFIC_MS 400
#define PACKET 1500		/* an answer to a packet is much shorter */
#define NOISE 600		/* other devices send this much to all */

enum state { ASKING, CONFIRM, WORKING, ANSWERED };
enum action { NONE, FINISH, SEND, LEAVE, AGAIN, PICK, QUIET };

static const char *const questions[] = {
	QT_TRANSLATE_NOOP("Talk", "How do you feel?"),
	    QT_TRANSLATE_NOOP("Talk", "How much battery is left?"),
	QT_TRANSLATE_NOOP("Talk", "Is the Wi-Fi signal good?"),
	    QT_TRANSLATE_NOOP("Talk", "Do you have enough memory?"),
	QT_TRANSLATE_NOOP("Talk", "What is new in the log?"),
	    QT_TRANSLATE_NOOP("Talk", "Make the screen darker")
};
static const char *const photo_questions[] = {
	QT_TRANSLATE_NOOP("Talk", "What is this?"),
	    QT_TRANSLATE_NOOP("Talk", "What is wrong here?"),
	QT_TRANSLATE_NOOP("Talk", "Read the text"),
	    QT_TRANSLATE_NOOP("Talk", "How does it work?")
};

static struct {
	enum state state;
	enum mood mood;
	int microphone, voice;	/* the sound device and the recording */
	int photo;		/* the questions are about the picture */
	int lost;		/* there was no room for it */
	const char *picked;	/* the written question, or NULL */
	size_t recorded;
	int level, noise, blocks, loud;
	uint64_t spoke_at;
	pid_t child;
	int input, output;	/* of the child */
	uint64_t until, silent_at;	/* the end of the speech */
	char line[4096];
	size_t length;
	char question[512], answer[2048];
	char steps[4][64];
	int step_count, failed;
	int speaking, mute;	/* the answer has a voice, or cannot get one */
	int reserve;		/* percent of the sound before it continues */
	uint64_t look_at;
	/* What the network does for the question, from its counters. */
	enum { WAITS, SENDS, GETS } network;
	struct traffic last, base;	/* the last look, and before this step */
	int sent;			/* the request, or a part of it */
	uint64_t traffic_at, moved_at;
	unsigned int first;	/* of the questions on the page */
	int scroll, height;
	struct zone {
		int x, y, width, height;
		enum action action;
		int value;
	} zones[6], down;
	size_t zone_count;
	int touched, moved, down_y, last_y;
	int drawing, leave;
} t = { .microphone = -1, .voice = -1, .child = -1, .input = -1,
    .output = -1, .mood = MOOD_CALM };

static void
close_fd(int *fd)
{
	if (*fd != -1)
		(void)close(*fd);
	*fd = -1;
}

/* The key is one line. Keep it only for the start of the child. */
static int
read_key(char *key, size_t size)
{
	const int fd = open(TALK_KEY, O_RDONLY | O_CLOEXEC);
	ssize_t length = -1;

	if (fd != -1) {
		length = read(fd, key, size - 1);
		(void)close(fd);
	}
	key[length > 0 ? length : 0] = '\0';
	key[strcspn(key, "\r\n \t")] = '\0';
	return key[0] == '\0' ? -1 : 0;
}

int
talk_ready(void)
{
	char key[512];
	const int ready = access(TALK_PROGRAM, X_OK) == 0 &&
	    access(TALK_SCRIPT, R_OK) == 0 && access(TALK_CONFIG, R_OK) == 0 &&
	    read_key(key, sizeof(key)) == 0;

	explicit_memset(key, 0, sizeof(key));
	return ready;
}

/* These are the first strings with their names in the file, so do not read all
 * of the JSON. */
static void
config_string(const char *field, char *value, size_t size)
{
	char text[4096], name[32], *at, *end;
	FILE *f = fopen(TALK_CONFIG, "r");
	size_t length;

	value[0] = '\0';
	if (f == NULL)
		return;
	length = fread(text, 1, sizeof(text) - 1, f);
	(void)fclose(f);
	text[length] = '\0';
	(void)snprintf(name, sizeof(name), "\"%s\"", field);
	at = strstr(text, name);
	if (at == NULL || (at = strchr(at + strlen(name), '"')) == NULL ||
	    (end = strchr(++at, '"')) == NULL || (size_t)(end - at) >= size)
		return;
	memcpy(value, at, (size_t)(end - at));
	value[end - at] = '\0';
}

void
talk_model(char *name, size_t size)
{
	config_string("alias", name, size);
}

void
talk_server(char *name, size_t size)
{
	char url[256], *host;

	config_string("baseUrl", url, sizeof(url));
	host = strstr(url, "://");
	host = host == NULL ? url : host + 3;
	host[strcspn(host, "/:")] = '\0';
	(void)snprintf(name, size, "%s", host);
}

static void
stop_recording(void)
{
	close_fd(&t.microphone);
	close_fd(&t.voice);
}

static void
stop_child(void)
{
	close_fd(&t.input);
	close_fd(&t.output);
	if (t.child != -1) {
		(void)kill(t.child, SIGTERM);
		while (waitpid(t.child, NULL, 0) == -1 && errno == EINTR)
			;
	}
	t.child = -1;
	(void)unlink(TALK_VOICE);
	(void)unlink(SAY_STATE);
	if (t.speaking) {
		t.speaking = 0;
		t.mood = MOOD_CALM;
		t.drawing = 1;
	}
}

static void
fail(const char *text)
{
	stop_recording();
	stop_child();
	(void)snprintf(t.answer, sizeof(t.answer), "%s", text);
	t.failed = 1;
	t.state = ANSWERED;
	t.mood = MOOD_SAD;
	t.scroll = 0;
	t.drawing = 1;
}

/* Start Spark with the recording, or with a written question. */
static void
ask(const char *question, uint64_t now)
{
	char key[600], note[160], language[32];
	size_t length;
	char program[] = TALK_PROGRAM, script[] = TALK_SCRIPT;
	char config[] = TALK_CONFIG, text[] = "text", format[] = "mulaw";
	char rate[8], voice[] = TALK_VOICE, photo[] = TALK_PHOTO;
	char *const picture = t.photo ? photo : NULL;
	char path[] = "PATH=/bin:/sbin:/usr/bin:/usr/sbin", home[] = "HOME=/tmp";
	char *const argv[] = { program, script, config,
	    question != NULL ? text : format,
	    question != NULL ? picture : rate,
	    question != NULL ? NULL : voice, picture, NULL };
	char aloud[] = "SPARK_ALOUD=1";
	char *const envp[] = { path, home, key, note, language,
	    settings.aloud ? aloud : NULL, NULL };
	int in[2] = { -1, -1 }, out[2] = { -1, -1 };

	stop_recording();
	(void)snprintf(rate, sizeof(rate), "%d", RATE);
	(void)snprintf(note, sizeof(note), "%s", "SPARK_ROLE_NOTE=");
	(void)snprintf(note + strlen(note), sizeof(note) - strlen(note),
	    /*: This is for the model. Name the language of the translation. */
	    translate("Talk", "Always answer in English. Humor: %d of 100."),
	    settings.humor);
	(void)snprintf(language, sizeof(language), "SPARK_LANGUAGE=%s",
	    settings_language());
	config_string("keyEnv", key, 64);
	length = strlen(key);
	key[length++] = '=';
	if (length == 1 || read_key(key + length, sizeof(key) - length) == -1 ||
	    pipe2(in, O_CLOEXEC) == -1 || pipe2(out, O_CLOEXEC) == -1) {
		close_fd(&in[0]);
		close_fd(&in[1]);
		explicit_memset(key, 0, sizeof(key));
		fail(translate("Talk", "I found no key for the model."));
		return;
	}
	t.child = vfork();
	if (t.child == 0) {
		(void)signal(SIGPIPE, SIG_DFL);
		/* The screen runs in the background, but not the question. */
		(void)setpriority(PRIO_PROCESS, 0, 0);
		(void)dup2(in[0], STDIN_FILENO);
		(void)dup2(out[1], STDOUT_FILENO);
		(void)execve(argv[0], argv, envp);
		_exit(127);
	}
	explicit_memset(key, 0, sizeof(key));
	(void)close(in[0]);
	(void)close(out[1]);
	t.input = in[1];
	t.output = out[0];
	if (t.child == -1) {
		fail(translate("Talk",
		    "There was not enough memory to think."));
		return;
	}
	(void)fcntl(t.output, F_SETFL, O_NONBLOCK);
	t.question[0] = t.answer[0] = '\0';
	if (question != NULL) {
		(void)snprintf(t.question, sizeof(t.question), "%s", question);
		if (dprintf(t.input, "%s\n", question) < 0) {
			fail(translate("Talk", "I cannot start Spark."));
			return;
		}
	}
	t.length = 0;
	t.step_count = t.failed = t.scroll = t.mute = 0;
	t.until = now + LIMIT_MS;
	(void)device_traffic(&t.last);
	t.network = WAITS;
	t.sent = 0;
	t.moved_at = now;
	t.traffic_at = now + TRAFFIC_MS;
	t.state = WORKING;
	t.mood = MOOD_THINKS;
	t.drawing = 1;
}

static void
listen(int microphone)
{
	t.state = ASKING;
	t.mood = MOOD_CALM;
	t.recorded = 0;
	t.picked = NULL;
	t.level = t.noise = t.blocks = t.loud = 0;
	t.spoke_at = NEVER;
	t.drawing = 1;
	if (!microphone)
		return;
	(void)unlink(TALK_VOICE);
	t.voice = open(TALK_VOICE, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	t.microphone = t.voice == -1 ? -1 : device_microphone(RATE);
	if (t.microphone == -1)
		stop_recording();
	else
		t.mood = MOOD_LISTENS;
}

const char *
talk_new_photo(void)
{
	/* Only root can write in /var/run, so the directory is ours. */
	(void)mkdir(TALK_DIRECTORY, 0700);
	(void)unlink(TALK_PHOTO);
	return TALK_PHOTO;
}

void
talk_drop_photo(void)
{
	(void)unlink(TALK_PHOTO);
	t.photo = 0;
}

int
talk_open(int photo, int microphone)
{
	if (panel_open() == -1)
		return -1;
	(void)mkdir(TALK_DIRECTORY, 0700);
	/* If there was no room for the file, ask without the picture. */
	t.photo = photo && access(TALK_PHOTO, R_OK) == 0;
	t.lost = photo && !t.photo;
	t.first = 0;
	t.leave = t.touched = t.moved = 0;
	listen(microphone);
	return 0;
}

void
talk_stop(void)
{
	stop_recording();
	stop_child();
	talk_drop_photo();
}

void
talk_close(struct eqml_ui *ui)
{
	talk_stop();
	explicit_memset(t.question, 0, sizeof(t.question));
	explicit_memset(t.answer, 0, sizeof(t.answer));
	panel_close(ui);
}

enum mood
talk_mood(void)
{
	return t.mood;
}

/* The mean loudness of a block of mu-law sound. */
static int
loudness(const uint8_t *data, size_t length)
{
	long sum = 0;

	for (size_t i = 0; i < length; i++) {
		const int u = ~data[i] & 0x7f;

		sum += (((u & 15) << 3 | 0x84) << (u >> 4)) - 0x84;
	}
	return (int)(sum / (long)length);
}

/* The button of the user is a permission to send, but not the silence. */
static void
end_recording(int permitted, uint64_t now)
{
	stop_recording();
	if (t.recorded < SHORTEST) {
		(void)unlink(TALK_VOICE);
		t.mood = MOOD_CALM;
		t.drawing = 1;
	} else if (settings.ask_outside && !permitted) {
		t.state = CONFIRM;
		t.mood = MOOD_CALM;
		t.drawing = 1;
	} else {
		ask(NULL, now);
	}
}

static void
record(uint64_t now)
{
	uint8_t data[BLOCK];
	ssize_t length;

	while ((length = read(t.microphone, data, sizeof(data))) > 0) {
		const int loud = loudness(data, (size_t)length);

		if (write(t.voice, data, (size_t)length) != length) {
			fail(translate("Talk",
			    "There was no room for the recording."));
			return;
		}
		t.recorded += (size_t)length;
		/* The first blocks have the click of the start. */
		if (++t.blocks < 4)
			continue;
		if (t.blocks == 4 || loud < t.noise)
			t.noise = loud;
		else
			t.noise += (loud - t.noise) / 128 + 1;
		t.level = loud;
		if (loud > 3 * t.noise + 100) {
			if (++t.loud > 3)
				t.spoke_at = now;
		}
		t.drawing = 1;
		if (t.recorded >= LONGEST)
			break;
	}
	if (length == -1 && errno != EAGAIN && errno != EINTR) {
		stop_recording();
		t.mood = MOOD_CALM;
		t.drawing = 1;
	} else if (t.recorded >= LONGEST ||
	    (t.spoke_at != NEVER && now >= t.spoke_at + 1600)) {
		end_recording(0, now);
	}
}

static char *
next_field(char **line)
{
	char *field = *line, *tab = strchr(field, '\t');

	if (tab == NULL) {
		*line = field + strlen(field);
	} else {
		*tab = '\0';
		*line = tab + 1;
	}
	return field;
}

static void
take_event(char *line, uint64_t now)
{
	static const struct {
		const char *reason;
		const char *text;
	} failures[] = {
		{ "key",
		    QT_TRANSLATE_NOOP("Talk",
		    "The key does not work. Check it.") },
		{ "limit",
		    QT_TRANSLATE_NOOP("Talk",
		    "The model is busy. Ask a little later.") },
		{ "network",
		    QT_TRANSLATE_NOOP("Talk",
		    "I cannot reach the model. Check the network.") },
		{ "voice",
		    QT_TRANSLATE_NOOP("Talk",
		    "The server cannot recognize speech. Touch a question.") },
		{ "photo",
		    QT_TRANSLATE_NOOP("Talk",
		    "I cannot read the photo. Take another one.") },
		{ "speech",
		    QT_TRANSLATE_NOOP("Talk",
		    "I did not hear that. Please say it again.") },
		{ "model",
		    QT_TRANSLATE_NOOP("Talk",
		    "The answer made no sense. Ask again.") }
	};
	static const struct {
		const char *name;
		const char *title;
	} readings[] = {
		{ "state", QT_TRANSLATE_NOOP("Talk", "Load and memory") },
		    { "battery", QT_TRANSLATE_NOOP("Talk", "Battery") },
		{ "motion", QT_TRANSLATE_NOOP("Talk", "Motion and compass") },
		    { "wifi", "Wi-Fi" },
		{ "storage", QT_TRANSLATE_NOOP("Talk", "Storage") },
		{ "programs", QT_TRANSLATE_NOOP("Talk", "Programs") }, { "log",
		    QT_TRANSLATE_NOOP("Talk", "Kernel log") }
	};
	const char *kind = next_field(&line);

	t.drawing = 1;
	if (strcmp(kind, "heard") == 0) {
		(void)snprintf(t.question, sizeof(t.question), "%s", line);
	} else if (strcmp(kind, "read") == 0) {
		const size_t last = COUNT(t.steps) - 1;

		const char *name = next_field(&line), *title = line;

		/* The configuration has its titles in one language only. */
		for (size_t i = 0; i < COUNT(readings); i++)
			if (strcmp(name, readings[i].name) == 0)
				title = translate("Talk", readings[i].title);
		if ((size_t)t.step_count > last) {
			memmove(t.steps[0], t.steps[1], last * sizeof(t.steps[0]));
			t.step_count = (int)last;
		}
		(void)snprintf(t.steps[t.step_count++], sizeof(t.steps[0]), "%s",
		    title);
	} else if (strcmp(kind, "set") == 0) {
		const char *name = next_field(&line);
		const int ok = settings_change(name, atoi(line)) == 0;

		/* After an error the end of the output comes next. */
		if (write(t.input, ok ? "ok\n" : "no\n", 3) != 3)
			close_fd(&t.input);
	} else if (strcmp(kind, "answer") == 0) {
		(void)snprintf(t.answer, sizeof(t.answer), "%s", line);
		t.state = ANSWERED;
		t.mood = MOOD_HAPPY;
	} else if (strcmp(kind, "speak") == 0) {
		t.speaking = 1;
		t.reserve = 0;
		t.look_at = now + LOOK_MS;
		t.mood = MOOD_WAITS;
	} else if (strcmp(kind, "mute") == 0) {
		t.mute = 1;
	} else if (strcmp(kind, "failed") == 0) {
		for (size_t i = 0; i < COUNT(failures); i++)
			if (strcmp(line, failures[i].reason) == 0) {
				fail(translate("Talk", failures[i].text));
				return;
			}
		fail(translate("Talk", "The setup of Spark is wrong."));
	}
}

static void
hear_child(uint64_t now)
{
	ssize_t length;

	for (;;) {
		char *line = t.line, *end;

		length = read(t.output, t.line + t.length,
		    sizeof(t.line) - 1 - t.length);
		if (length <= 0)
			break;
		t.length += (size_t)length;
		t.line[t.length] = '\0';
		while ((end = strchr(line, '\n')) != NULL) {
			*end = '\0';
			take_event(line, now);
			if (t.child == -1)
				return;
			line = end + 1;
		}
		t.length = strlen(line);
		memmove(t.line, line, t.length + 1);
		if (t.length == sizeof(t.line) - 1)
			t.length = 0;
	}
	if (length == -1 && (errno == EAGAIN || errno == EINTR))
		return;
	/* The end of the program. */
	if (t.state == WORKING)
		fail(translate("Talk", "I lost my thought. Ask again."));
	else {
		if (t.speaking)
			t.silent_at = now;
		stop_child();
	}
}

/* A request goes out in full packets. The answer comes after it, and then only
 * short confirmations go out. */
static void
look_at_traffic(uint64_t now)
{
	struct traffic n;
	uint64_t out, in;

	t.traffic_at = now + TRAFFIC_MS;
	if (device_traffic(&n) == -1)
		return;
	out = n.sent - t.last.sent;
	in = n.received - t.last.received;
	if (out >= PACKET) {
		if (t.network != SENDS)
			t.base = t.last;
		t.network = SENDS;
		t.sent = 1;
		t.moved_at = now;
	} else if (t.sent && in >= NOISE && in > 2 * out) {
		if (t.network != GETS)
			t.base = t.last;
		t.network = GETS;
		t.moved_at = now;
	} else if (now - t.moved_at >= 2 * TRAFFIC_MS) {
		t.network = WAITS;
	}
	t.last = n;
	t.drawing = 1;
}

static void
network_text(char *text, size_t size)
{
	const uint64_t bytes = t.network == SENDS ? t.last.sent - t.base.sent :
	    t.last.received - t.base.received;

	if (t.network == WAITS)
		(void)snprintf(text, size, translate("Talk", "Waiting · %d s"),
		    (int)((t.traffic_at - t.moved_at) / 1000));
	else
		(void)snprintf(text, size, t.network == SENDS ?
		    translate("Talk", "Sending · %d KB") :
		    translate("Talk", "Receiving · %d KB"), (int)((bytes +
		    1023) / 1024));
}

/* Another player has no such file, so regard it as playing. */
static void
look_at_speech(uint64_t now)
{
	const int fd = open(SAY_STATE, O_RDONLY | O_CLOEXEC);
	unsigned char byte = 100;

	if (fd != -1) {
		if (read(fd, &byte, 1) != 1)
			byte = 0;
		(void)close(fd);
	}
	t.look_at = now + LOOK_MS;
	if (byte != t.reserve) {
		t.reserve = byte;
		t.mood = byte < 100 ? MOOD_WAITS : MOOD_SPEAKS;
		t.drawing = 1;
	}
}

/* Draw text in lines of whole words. Return the y after the last one. */
static int
paragraph(int y, const char *text, uint16_t color, int lines)
{
	while (*text != '\0' && lines-- > 0) {
		char line[256];
		size_t length = 0, fits = 0;

		for (;;) {
			const size_t word = strcspn(text + length, " ");

			if (length + word >= sizeof(line))
				break;
			memcpy(line, text, length + word);
			line[length + word] = '\0';
			if (panel_text_width(SMALL, line) > WIDE)
				break;
			fits = length += word;
			if (text[length] == '\0')
				break;
			length++;
		}
		/* A word that is longer than a line gets dots. */
		if (fits == 0)
			fits = strcspn(text, " ");
		(void)snprintf(line, sizeof(line), "%.*s", (int)fits, text);
		panel_text(SMALL, LEFT, y, WIDE, lines == 0 &&
		    text[fits] != '\0' ? "…" : line, color);
		y += LINE;
		text += fits;
		while (*text == ' ')
			text++;
	}
	return y;
}

static int
zone(int x, int y, int width, int height, enum action action, int value)
{
	if (t.zone_count == COUNT(t.zones))
		return 0;
	t.zones[t.zone_count++] = (struct zone){ x, y, width, height, action,
	    value };
	return t.touched && !t.moved && t.down.action == action &&
	    t.down.value == value;
}

static void
button(int x, int width, const char *label, enum action action, int strong)
{
	const int on = zone(x, BUTTONS, width, 66, action, 0);

	panel_round(x, BUTTONS, width, 56, 18, strong ? (on ? CREAM : ORANGE) :
	    on ? CARD_ON : CARD);
	panel_text(BOLD, x + (width - panel_text_width(BOLD, label)) / 2,
	    BUTTONS + 15, width, label, strong ? INK : CREAM);
}

static void
centered(int y, const char *text, uint16_t color)
{
	panel_text(SMALL, 240 - panel_text_width(SMALL, text) / 2, y, WIDE,
	    text, color);
}

static void
draw_asking(void)
{
	int y = 290;

	if (t.microphone != -1) {
		const int least = 3 * t.noise + 100;
		int width = t.level * 60 / least;

		width = width < 8 ? 8 : width > 200 ? 200 : width;
		centered(y - 4, t.lost ?
		    translate("Talk",
		    "The photo is lost. Ask about the board:") :
		    t.photo ?
		    translate("Talk", "Ask about the photo, or touch:") :
		    translate("Talk", "I am listening. Or touch a question:"),
		    MUTED);
		panel_round(240 - width / 2, y + 22, width, 6, 3, ORANGE);
	} else {
		centered(y, settings.microphone ?
		    translate("Talk", "Touch a question:") :
		    translate("Talk",
		    "The microphone is off. Touch a question:"), MUTED);
	}
	y = 326;
	for (int i = 0; i < 2; i++, y += 42) {
		const char *const *list = t.photo ? photo_questions : questions;
		const int n = (int)((t.first + (unsigned int)i) % (t.photo ?
		    COUNT(photo_questions) : COUNT(questions)));
		const int on = zone(LEFT, y - 2, WIDE, 42, PICK, n);

		panel_round(LEFT, y, WIDE, 38, 14, on ? CARD_ON : CARD);
		centered(y + 9, translate("Talk", list[n]), CREAM);
	}
	if (t.microphone != -1) {
		button(LEFT, 268, translate("Talk", "Send"), FINISH, 1);
		button(306, 146, translate("Talk", "Cancel"), LEAVE, 0);
	} else {
		button(LEFT, 268, translate("Talk", "Talk"), AGAIN, 1);
		button(306, 146, translate("Talk", "Close"), LEAVE, 0);
	}
}

static void
draw_confirm(void)
{
	char text[160], server[64];

	if (t.picked != NULL)
		(void)snprintf(text, sizeof(text), "%s",
		    translate("Talk", "Send the photo?"));
	else
		(void)snprintf(text, sizeof(text), t.photo ?
		    translate("Talk", "Send the photo and %d s of voice?") :
		    translate("Talk", "Send the recording, %d s?"),
		    (int)((t.recorded + RATE / 2) / RATE));
	panel_text(BOLD, 240 - panel_text_width(BOLD, text) / 2, 296, WIDE, text,
	    CREAM);
	talk_server(server, sizeof(server));
	(void)snprintf(text, sizeof(text), translate("Talk", "It goes to %s."),
	    server);
	centered(334, text, MUTED);
	centered(334 + LINE,
	    translate("Talk", "The model can read the board's sensors."),
	    MUTED);
	button(LEFT, 268, translate("Talk", "Send"), SEND, 1);
	button(306, 146, translate("Talk", "No"), LEAVE, 0);
}

static void
draw_working(void)
{
	char text[64];
	int y = 288;

	if (t.question[0] != '\0')
		y = paragraph(y, t.question, MUTED, 1) + 4;
	for (int i = t.step_count > 3 ? t.step_count - 3 : 0; i < t.step_count;
	    i++, y += LINE) {
		panel_icon(ICON_CHECK, LEFT - 4, y - 4, MINT);
		panel_text(SMALL, LEFT + 30, y, WIDE - 30, t.steps[i], CREAM);
	}
	panel_text(SMALL, LEFT, y, WIDE, t.question[0] == '\0' ?
	    translate("Talk", "Reading the words…") : t.photo ?
	    translate("Talk", "Looking at the photo…") :
	    translate("Talk", "Thinking…"), ORANGE);
	network_text(text, sizeof(text));
	panel_text(SMALL, LEFT + WIDE - panel_text_width(SMALL, text), y, WIDE,
	    text, MUTED);
	button(106, 268, translate("Talk", "Cancel"), LEAVE, 0);
}

static void
draw_answer(void)
{
	const int room = BUTTONS - 8 - ANSWER_TOP;

	if (t.speaking && t.reserve < 100) {
		const int x = panel_text(SMALL, LEFT, 284, WIDE,
		    translate("Talk", "Loading speech…"), ORANGE) + 14;
		const int width = LEFT + WIDE - x;

		panel_round(x, 291, width, 8, 4, CARD_ON);
		panel_round(x, 291, 8 + (width - 8) * t.reserve / 100, 8, 4,
		    ORANGE);
	} else if (t.mute || t.question[0] != '\0')
		(void)panel_text(SMALL, LEFT, 284, WIDE, t.mute ?
		    translate("Talk", "There is no voice now, please read:") :
		    t.question,
		    MUTED);
	panel_clip(ANSWER_TOP, BUTTONS - 8);
	t.height = paragraph(ANSWER_TOP - t.scroll, t.answer, CREAM, 100) +
	    t.scroll - ANSWER_TOP;
	if (t.height > room)
		panel_round(468, ANSWER_TOP + (room - 30) * t.scroll /
		    (t.height - room), 4, 30, 2, CARD_ON);
	panel_clip(TALK_TOP, 480);
	if (t.speaking)
		button(LEFT, 268, translate("Talk", "Stop"), QUIET, 1);
	else
		button(LEFT, 268, t.failed ? translate("Talk", "Try again") :
		    translate("Talk", "Ask again"), AGAIN,
		    1);
	button(306, 146, translate("Talk", "Close"), LEAVE, 0);
}

static void
act(const struct zone *z, uint64_t now)
{
	switch (z->action) {
	case FINISH:
		end_recording(1, now);
		break;
	case SEND:
		ask(t.picked, now);
		break;
	case PICK:
		t.first += 2;
		if (!t.photo) {
			ask(translate("Talk", questions[z->value]), now);
			break;
		}
		stop_recording();
		(void)unlink(TALK_VOICE);
		t.picked = translate("Talk", photo_questions[z->value]);
		if (!settings.ask_outside) {
			ask(t.picked, now);
			break;
		}
		t.state = CONFIRM;
		t.mood = MOOD_CALM;
		t.drawing = 1;
		break;
	case AGAIN:
		stop_child();
		listen(settings.microphone);
		break;
	case QUIET:
		t.silent_at = now;
		stop_child();
		break;
	case LEAVE:
		t.leave = 1;
		break;
	case NONE:
		break;
	}
}

void
talk_press(uint64_t now)
{
	const struct zone z = { .action = t.state == CONFIRM ? SEND :
	    t.state == ANSWERED || (t.state == ASKING && t.microphone == -1) ?
	    AGAIN : t.state == ASKING ? FINISH : NONE };

	act(&z, now);
}

int
talk_pointer(enum eqml_phase phase, int x, int y, uint64_t now)
{
	const int most = t.height - (BUTTONS - 8 - ANSWER_TOP);

	if (phase == EQML_DOWN) {
		t.touched = 1;
		t.moved = 0;
		t.down_y = t.last_y = y;
		t.down = (struct zone){ .action = NONE };
		for (size_t i = 0; i < t.zone_count; i++) {
			const struct zone *z = &t.zones[i];

			if (x >= z->x && x < z->x + z->width && y >= z->y &&
			    y < z->y + z->height)
				t.down = *z;
		}
		/* The speech can end just before a touch of its button. */
		if (t.down.action == AGAIN && now < t.silent_at + 700)
			t.down.action = NONE;
		t.drawing = 1;
	} else if (!t.touched) {
		/* The panel first reports the way to the new touch. */
	} else if (phase == EQML_MOVE) {
		if (t.state != ANSWERED || t.down.action != NONE ||
		    (!t.moved && abs(y - t.down_y) < SLIP))
			return 0;
		if (t.moved)
			t.scroll += t.last_y - y;
		t.scroll = t.scroll > most ? most : t.scroll;
		t.scroll = t.scroll < 0 ? 0 : t.scroll;
		t.moved = 1;
		t.last_y = y;
		t.drawing = 1;
	} else {
		const struct zone *z = &t.down;

		t.touched = 0;
		t.drawing = 1;
		if (phase == EQML_UP && !t.moved && x >= z->x - SLIP &&
		    x < z->x + z->width + SLIP && y >= z->y - SLIP &&
		    y < z->y + z->height + SLIP)
			act(z, now);
	}
	return t.leave;
}

int
talk_wait(struct pollfd *pfd, uint64_t now)
{
	pfd->fd = t.microphone != -1 ? t.microphone : t.output;
	pfd->events = POLLIN;
	if (t.drawing)
		return 0;
	if (t.state == WORKING)
		return t.traffic_at <= now ? 0 : (int)(t.traffic_at - now);
	if (t.speaking)
		return t.look_at <= now ? 0 : (int)(t.look_at - now);
	return -1;
}

int
talk_work(struct eqml_ui *ui, const struct pollfd *pfd, uint64_t now)
{
	static void (*const pages[])(void) = { draw_asking, draw_confirm,
	    draw_working, draw_answer };

	if (pfd->fd != -1 && pfd->revents != 0) {
		if (pfd->fd == t.microphone)
			record(now);
		else if (pfd->fd == t.output)
			hear_child(now);
	}
	if (t.state == WORKING && now >= t.until)
		fail(translate("Talk", "This takes too long. Ask again."));
	if (t.state == WORKING && now >= t.traffic_at)
		look_at_traffic(now);
	if (t.speaking && now >= t.look_at)
		look_at_speech(now);
	if (!t.drawing)
		return 0;
	t.drawing = 0;
	t.zone_count = 0;
	panel_clip(TALK_TOP, 480);
	panel_fill(0, TALK_TOP, 480, 480 - TALK_TOP, BG);
	pages[t.state]();
	return panel_show(ui) == -1 ? -1 : 1;
}
