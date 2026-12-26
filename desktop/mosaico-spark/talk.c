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
#include "mosaico-spark.h"
#include "say.h"
#include "settings.h"
#include "sound.h"
#include "talk.h"
#include "translate.h"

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
#define N(name) eqml_spark_node_##name
#define P(name) eqml_spark_property_##name
#define T(name) eqml_spark_text_##name
#define STEPS eqml_spark_count_talkPage_steps
#define RATE 16000		/* bytes of mu-law sound per second */
#define LONGEST (10 * RATE)
#define SHORTEST (RATE / 2)
#define BLOCK 1024		/* 64 ms */
#define LIMIT_MS 90000		/* for one answer */
#define LATE_MS 800		/* a touch for the end of the speech */
#define LOOK_MS 200		/* at the state of the speech */
#define TRAFFIC_MS 400
#define PACKET 1500		/* an answer to a packet is much shorter */
#define NOISE 600		/* other devices send this much to all */

/* The numbers of talkState in Spark.qml. */
enum state { ASKING, CONFIRM, WORKING, ANSWERED };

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
	char steps[STEPS][64];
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
	int fresh;		/* show the answer from its start */
	int changed;		/* the properties are old */
	int leave;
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
		t.changed = 1;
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
	t.fresh = 1;
	t.changed = 1;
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
	t.step_count = t.failed = t.mute = 0;
	t.until = now + LIMIT_MS;
	(void)device_traffic(&t.last);
	t.network = WAITS;
	t.sent = 0;
	t.moved_at = now;
	t.traffic_at = now + TRAFFIC_MS;
	t.state = WORKING;
	t.mood = MOOD_THINKS;
	t.changed = 1;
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
	t.changed = 1;
	if (!microphone)
		return;
	sound_stop();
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

void
talk_open(int photo, int microphone)
{
	(void)mkdir(TALK_DIRECTORY, 0700);
	/* If there was no room for the file, ask without the picture. */
	t.photo = photo && access(TALK_PHOTO, R_OK) == 0;
	t.lost = photo && !t.photo;
	t.first = 0;
	t.leave = 0;
	listen(microphone);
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
	explicit_memset(t.line, 0, sizeof(t.line));
	t.length = 0;
	/* The Runtime clears the old text. */
	(void)eqml_ui_set(ui, T(question), "");
	(void)eqml_ui_set(ui, T(answerText), "");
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
		t.changed = 1;
	} else if (settings.ask_outside && !permitted) {
		t.state = CONFIRM;
		t.mood = MOOD_CALM;
		t.changed = 1;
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
		t.changed = 1;
		if (t.recorded >= LONGEST)
			break;
	}
	if (length == -1 && errno != EAGAIN && errno != EINTR) {
		stop_recording();
		t.mood = MOOD_CALM;
		t.changed = 1;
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

	t.changed = 1;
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
		t.fresh = 1;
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
	t.changed = 1;
}

/* Seconds of silence, or KB of this step. */
static int
network_amount(void)
{
	if (t.network == WAITS)
		return (int)((t.traffic_at - t.moved_at) / 1000);
	return (int)(((t.network == SENDS ? t.last.sent - t.base.sent :
	    t.last.received - t.base.received) + 1023) / 1024);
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
		t.changed = 1;
	}
}

/* Give all values to Talk.qml. */
static int
show(struct eqml_ui *ui)
{
	const char *const *list = t.photo ? photo_questions : questions;
	const unsigned int count = t.photo ? COUNT(photo_questions) :
	    COUNT(questions);
	const int width = t.level * 60 / (3 * t.noise + 100);
	const struct { size_t property; int value; } values[] = {
		{ P(talkState), t.state },
		{ P(microphone), settings.microphone },
		{ P(listening), t.microphone != -1 },
		{ P(loudness), width < 8 ? 8 : width > 200 ? 200 : width },
		{ P(photo), t.photo }, { P(photoLost), t.lost },
		{ P(written), t.picked != NULL },
		{ P(seconds), (int)((t.recorded + RATE / 2) / RATE) },
		{ P(stepCount), t.step_count }, { P(network), t.network },
		{ P(networkAmount), network_amount() },
		{ P(failed), t.failed }, { P(mute), t.mute },
		{ P(speaking), t.speaking }, { P(reserve), t.reserve }
	};
	/* The program and the model can send wrong bytes. */
	char text[sizeof(t.answer) + 4];

	for (size_t i = 0; i < COUNT(values); i++)
		if (eqml_ui_set_int(ui, values[i].property,
		    values[i].value) == -1)
			return -1;
	for (size_t i = 0; i < eqml_spark_count_talkPage_questions; i++)
		if (eqml_ui_set(ui, T(talkPage_questions_label) + i *
		    eqml_spark_text_step_talkPage_questions,
		    translate("Talk", list[(t.first + i) % count])) == -1)
			return -1;
	for (int i = 0; i < t.step_count; i++)
		if (eqml_ui_set(ui, T(talkPage_steps_title) + (size_t)i *
		    eqml_spark_text_step_talkPage_steps,
		    readable(text, sizeof(text), t.steps[i])) == -1)
			return -1;
	if (t.state == CONFIRM) {
		char server[128];

		talk_server(server, sizeof(server));
		if (eqml_ui_set(ui, T(server),
		    readable(text, sizeof(text), server)) == -1)
			return -1;
	}
	if (eqml_ui_set(ui, T(question),
	    readable(text, sizeof(text), t.question)) == -1 ||
	    eqml_ui_set(ui, T(answerText),
	    readable(text, sizeof(text), t.answer)) == -1)
		return -1;
	explicit_memset(text, 0, sizeof(text));
	if (t.fresh && eqml_ui_set_content_y(ui, N(talkPage_answer), 0) == -1)
		return -1;
	t.fresh = 0;
	return 0;
}

/* A question of the page: its number counts from t.first. */
static void
pick(unsigned int row, uint64_t now)
{
	const unsigned int count = t.photo ? COUNT(photo_questions) :
	    COUNT(questions);
	const char *const text = translate("Talk", (t.photo ? photo_questions :
	    questions)[(t.first + row) % count]);

	/* The second one of two fast touches finds the old page. */
	if (t.state != ASKING)
		return;
	t.first += 2;
	if (!t.photo) {
		ask(text, now);
		return;
	}
	stop_recording();
	(void)unlink(TALK_VOICE);
	t.picked = text;
	if (!settings.ask_outside) {
		ask(t.picked, now);
		return;
	}
	t.state = CONFIRM;
	t.mood = MOOD_CALM;
	t.changed = 1;
}

void
talk_press(uint64_t now)
{
	if (t.state == CONFIRM) {
		ask(t.picked, now);
	} else if (t.state == ASKING && t.microphone != -1) {
		end_recording(1, now);
	} else if (t.state != WORKING) {
		stop_child();
		listen(settings.microphone);
	}
}

int
talk_signal(struct eqml_ui *ui, const char *name, uint64_t now)
{
	if (strcmp(name, "pickQuestion") == 0) {
		pick((unsigned int)eqml_ui_argument(ui, 0), now);
	} else if (strcmp(name, "talkNext") == 0) {
		/* The speech can end just before a touch of its button. */
		if (t.state != ANSWERED || now >= t.silent_at + LATE_MS)
			talk_press(now);
	} else if (strcmp(name, "stopSpeech") == 0) {
		t.silent_at = now;
		stop_child();
	} else if (strcmp(name, "leaveTalk") == 0) {
		t.leave = 1;
	} else {
		return 0;
	}
	return 1;
}

int
talk_left(void)
{
	return t.leave;
}

int
talk_wait(struct pollfd *pfd, uint64_t now)
{
	pfd->fd = t.microphone != -1 ? t.microphone : t.output;
	pfd->events = POLLIN;
	if (t.changed)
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
	if (!t.changed)
		return 0;
	t.changed = 0;
	return show(ui) == -1 ? -1 : 1;
}
