/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/resource.h>

#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "device.h"
#include "say.h"

#define STEP 2048	/* bytes for one write to the speaker */
#define HEADER 512	/* look for a WAV header in this many bytes */

/* The network and the screen can stop the stream for a moment. Collect this
 * much sound before the start, so that nobody hears it. */
#define START_MS 900
/* A slow network needs more time than the sound. If the speaker had to wait,
 * collect this much again: one long pause is better than many short ones. */
#define AGAIN_MS 3600
#define ROOM (48000 * 2 * AGAIN_MS / 1000)

static struct {
	int fd;			/* the speaker, or -1 before the start */
	int rate;
	uint8_t *data;		/* the sound that is not in the speaker */
	size_t length, need;	/* collect this much before the next sound */
	uint64_t finish;	/* the speaker has sound until this time */
	uint32_t bits;		/* of an incomplete group */
	int count, padding, escape;
	int checked;		/* for a WAV header */
	int state;		/* the file for the screen, or -1 */
	uint8_t shown;		/* its byte */
} s = { .fd = -1 };

/* close() waits for the sound in the kernel, so remove it first. */
static void
stop(int number)
{
	(void)number;
	if (s.fd != -1)
		device_silence(s.fd);
	_exit(1);
}

static uint64_t
now_ms(void)
{
	struct timespec now;

	(void)clock_gettime(CLOCK_MONOTONIC, &now);
	return (uint64_t)now.tv_sec * 1000 + (uint64_t)now.tv_nsec / 1000000;
}

/* The speech continues also if the screen cannot show this. */
static void
show(size_t percent)
{
	const uint8_t byte = (uint8_t)percent;

	if (s.state != -1 && byte != s.shown &&
	    pwrite(s.state, &byte, 1, 0) == 1)
		s.shown = byte;
}

/* The speaker has no more sound. */
static void
collect(void)
{
	s.need = (size_t)s.rate * 2 * AGAIN_MS / 1000;
	show(s.length * 100 / s.need);
}

/* Return the next character. Do not wait for it longer than for the sound. */
static int
next(void)
{
	static unsigned char data[1024];
	static ssize_t length, at;

	if (at < length)
		return data[at++];
	if (s.fd != -1 && s.need == STEP) {
		struct pollfd input = { .fd = STDIN_FILENO, .events = POLLIN };
		const uint64_t now = now_ms();

		if (poll(&input, 1, s.finish > now ?
		    (int)(s.finish - now) : 0) == 0)
			collect();
	}
	do {
		length = read(STDIN_FILENO, data, sizeof(data));
	} while (length == -1 && errno == EINTR);
	at = 0;
	return length > 0 ? data[at++] : EOF;
}

static int
play(void)
{
	size_t at = 0;
	const size_t whole = s.length & ~(size_t)1;
	const uint64_t now = now_ms();

	if (s.fd == -1) {
		s.fd = device_speaker(s.rate);
		if (s.fd == -1)
			return -1;
	}
	if (s.finish < now)
		s.finish = now;
	s.finish += whole * 500 / (size_t)s.rate;
	show(100);
	while (at < whole) {
		const ssize_t n = write(s.fd, s.data + at, whole - at);

		if (n > 0)
			at += (size_t)n;
		else if (n == 0 || errno != EINTR)
			return -1;
	}
	/* A sample can come in two parts. */
	if (s.length != whole)
		s.data[0] = s.data[whole];
	s.length -= whole;
	return 0;
}

/* Some servers send a WAV file. Its header has the rate, and it is no sound. */
static int
check_header(void)
{
	size_t at = 12;

	if (memcmp(s.data, "RIFF", 4) != 0)
		return 0;
	s.rate = s.data[24] | s.data[25] << 8 | s.data[26] << 16;
	while (at + 8 <= s.length && memcmp(s.data + at, "data", 4) != 0)
		at += 8 + ((size_t)s.data[at + 4] | (size_t)s.data[at + 5] << 8);
	at += 8;
	if (s.rate < 8000 || s.rate > 48000 || at > s.length)
		return -1;
	s.length -= at;
	memmove(s.data, s.data + at, s.length);
	return 0;
}

static int
put_byte(uint32_t byte)
{
	s.data[s.length++] = (uint8_t)byte;
	if (!s.checked && s.length == HEADER) {
		s.checked = 1;
		if (check_header() == -1)
			return -1;
		s.need = (size_t)s.rate * 2 * START_MS / 1000;
	}
	if (!s.checked)
		return 0;
	if (s.length < s.need) {
		if (s.need != STEP && s.length % STEP == 0)
			show(s.length * 100 / s.need);
		return 0;
	}
	if (s.need == STEP && now_ms() > s.finish) {
		collect();
		return 0;
	}
	/* Now the speaker has the reserve, so use small steps. */
	s.need = STEP;
	return play();
}

static int
value(int c)
{
	return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ?
	    c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 :
	    c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* Return -1 for a character that is not base64. */
static int
put_character(int c)
{
	int v;

	/* JSON can write "/" as "\/", but no other escape is base64. */
	if (s.escape && c != '/')
		return -1;
	s.escape = c == '\\';
	if (s.escape)
		return 0;
	if (c == '=') {
		s.padding = 1;
		return 0;
	}
	v = value(c);
	if (v == -1 || s.padding)
		return -1;
	s.bits = s.bits << 6 | (uint32_t)v;
	if (++s.count < 2)
		return 0;
	/* Each character after the first completes a byte. */
	return put_byte(s.bits >> (6 - 2 * (s.count - 1)) & 0xff) == -1 ? -1 :
	    s.count == 4 ? (s.count = 0) : 0;
}

int
say_main(const char *rate)
{
	int c, last = '\n', error = 0;

	/* The sound cannot wait for the pictures. */
	(void)setpriority(PRIO_PROCESS, 0, -10);
	(void)signal(SIGTERM, stop);
	(void)signal(SIGINT, stop);
	(void)signal(SIGHUP, stop);
	s.rate = atoi(rate);
	s.data = malloc(ROOM + 2);
	if (s.rate < 8000 || s.rate > 48000 || s.data == NULL)
		return 1;
	s.state = open(SAY_STATE, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
	    0600);
	s.shown = 100;
	show(0);
	while (error == 0 && (c = next()) != EOF) {
		if (c == '.' && last == '\n')
			break;
		if (c == '\n') {
			s.bits = 0;
			s.count = s.padding = s.escape = 0;
		} else {
			error = put_character(c);
		}
		last = c;
	}
	/* The rest, also of a sound that is shorter than the reserve. */
	if (error == 0 && s.length > 1)
		error = play();
	if (s.fd != -1) {
		if (device_drain(s.fd) == -1)
			error = -1;
		(void)close(s.fd);
	}
	free(s.data);
	return error == 0 ? 0 : 1;
}
