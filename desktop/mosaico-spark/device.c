/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/audioio.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/time.h>
#include <sys/utsname.h>
#include <sys/wait.h>

#include <netinet/in.h>
#include <arpa/inet.h>

#include <dev/wscons/wsconsio.h>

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

#define TIME_SERVER "netbsd.pool.ntp.org"
#define SINCE_1900 2208988800U
#define BUILT 1798070400	/* 2026-12-24: the time is not before this */

/* Run a program of the system and take the start of its output. */
static int
run(char *const argv[], char *output, size_t size)
{
	int pipes[2], status, got = 0;
	ssize_t count;
	pid_t pid;

	if (pipe2(pipes, O_CLOEXEC) == -1)
		return -1;
	pid = vfork();
	if (pid == 0) {
		(void)signal(SIGPIPE, SIG_DFL);
		(void)dup2(pipes[1], STDOUT_FILENO);
		(void)execv(argv[0], argv);
		_exit(127);
	}
	(void)close(pipes[1]);
	while (pid != -1 && (size_t)got < size - 1 &&
	    (count = read(pipes[0], output + got, size - 1 - (size_t)got)) > 0)
		got += (int)count;
	(void)close(pipes[0]);
	output[got] = '\0';
	if (pid == -1 || waitpid(pid, &status, 0) == -1)
		return -1;
	return WIFEXITED(status) && WEXITSTATUS(status) == 0 ? 0 : -1;
}

int
device_brightness(int percent)
{
	struct wsdisplay_param p = { .param = WSDISPLAYIO_PARAM_BRIGHTNESS };
	const int fd = open("/dev/ttyE0", O_RDWR | O_CLOEXEC | O_NONBLOCK);
	int error = -1;

	if (fd == -1)
		return -1;
	if (ioctl(fd, WSDISPLAYIO_GETPARAM, &p) != -1) {
		p.curval = p.min + (p.max - p.min) * percent / 100;
		error = ioctl(fd, WSDISPLAYIO_SETPARAM, &p);
	}
	(void)close(fd);
	return error;
}

int
device_volume(int percent)
{
	char program[] = "/usr/bin/mixerctl", option[] = "-w", value[32];
	char output[64];
	char *const argv[] = { program, option, value, NULL };

	(void)snprintf(value, sizeof(value), "outputs.master=%d",
	    percent * 255 / 100);
	return run(argv, output, sizeof(output));
}

int
device_battery(void)
{
	char program[] = "/usr/sbin/envstat", option[] = "-d";
	char name[] = "bq27220g0", output[512];
	char *const argv[] = { program, option, name, NULL };
	const char *line;

	if (run(argv, output, sizeof(output)) == -1 ||
	    (line = strstr(output, "battery voltage:")) == NULL)
		return -1;
	return (int)(strtod(line + 16, NULL) * 100 + 0.5);
}

void
device_version(char *text, size_t size)
{
	struct utsname u;

	if (uname(&u) == -1)
		text[0] = '\0';
	else
		(void)snprintf(text, size, "EmberBSD %s", u.release);
}

void
device_uptime(char *text, size_t size)
{
	struct timespec t;
	long minutes;

	if (clock_gettime(CLOCK_MONOTONIC, &t) == -1)
		t.tv_sec = 0;
	minutes = (long)(t.tv_sec / 60);
	if (minutes < 60)
		(void)snprintf(text, size, "%ld мин", minutes);
	else
		(void)snprintf(text, size, "%ld ч %ld мин", minutes / 60,
		    minutes % 60);
}

void
device_restart(void)
{
	char program[] = "/sbin/reboot", output[16];
	char *const argv[] = { program, NULL };

	(void)run(argv, output, sizeof(output));
}

int
device_microphone(int rate)
{
	struct audio_info info;
	const int fd = open("/dev/audio0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);

	if (fd == -1)
		return -1;
	AUDIO_INITINFO(&info);
	info.mode = AUMODE_RECORD;
	info.record.sample_rate = (unsigned int)rate;
	info.record.channels = 1;
	info.record.precision = 8;
	info.record.encoding = AUDIO_ENCODING_ULAW;
	if (ioctl(fd, AUDIO_SETINFO, &info) == -1) {
		(void)close(fd);
		return -1;
	}
	return fd;
}

int
device_speaker(int rate)
{
	struct audio_info info;
	const int fd = open("/dev/audio0", O_WRONLY | O_CLOEXEC);

	if (fd == -1)
		return -1;
	AUDIO_INITINFO(&info);
	info.mode = AUMODE_PLAY_ALL;
	info.play.sample_rate = (unsigned int)rate;
	info.play.channels = 1;
	info.play.precision = 16;
	info.play.encoding = AUDIO_ENCODING_SLINEAR_LE;
	if (ioctl(fd, AUDIO_SETINFO, &info) == -1) {
		(void)close(fd);
		return -1;
	}
	return fd;
}

int
device_drain(int fd)
{
	return ioctl(fd, AUDIO_DRAIN);
}

void
device_silence(int fd)
{
	(void)ioctl(fd, AUDIO_FLUSH);
}

int
device_clock_set(void)
{
	return time(NULL) >= BUILT;
}

/* SNTP, RFC 4330: one request without authentication. A static program with
 * the resolver is 290 KB larger, so ask the resolver of the system. */
int
device_set_clock(void)
{
	char program[] = "/usr/bin/timeout", limit[] = "1";
	char resolver[] = "/usr/bin/getent", table[] = "hosts";
	char name[] = TIME_SERVER, output[256];
	char *const argv[] = { program, limit, resolver, table, name, NULL };
	struct sockaddr_in server = { .sin_family = AF_INET,
	    .sin_port = htons(123) };
	struct timespec nonce;
	struct timeval now = { 0 };
	struct pollfd pfd = { .events = POLLIN };
	uint8_t packet[48] = { 0x23 }, sent[8];
	uint32_t seconds;
	int error = -1;

	if (run(argv, output, sizeof(output)) == -1)
		return -1;
	output[strcspn(output, " \t\n")] = '\0';
	if (inet_pton(AF_INET, output, &server.sin_addr) != 1)
		return -1;
	pfd.fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	/* The server returns this value, so a late answer cannot match. */
	(void)clock_gettime(CLOCK_MONOTONIC, &nonce);
	seconds = arc4random();
	memcpy(sent, &seconds, 4);
	memcpy(sent + 4, &nonce.tv_nsec, 4);
	memcpy(packet + 40, sent, 8);
	if (pfd.fd != -1 &&
	    connect(pfd.fd, (struct sockaddr *)&server, sizeof(server)) == 0 &&
	    send(pfd.fd, packet, sizeof(packet), 0) == sizeof(packet) &&
	    poll(&pfd, 1, 1000) == 1 &&
	    recv(pfd.fd, packet, sizeof(packet), 0) == sizeof(packet) &&
	    (packet[0] & 7) == 4 && packet[0] >> 6 != 3 &&
	    packet[1] >= 1 && packet[1] <= 15 &&
	    memcmp(packet + 24, sent, 8) == 0) {
		seconds = (uint32_t)packet[40] << 24 | (uint32_t)packet[41] << 16 |
		    (uint32_t)packet[42] << 8 | packet[43];
		/* The counter starts again in 2036; this is right until 2094. */
		now.tv_sec = (time_t)(uint32_t)(seconds - SINCE_1900);
		if (now.tv_sec >= BUILT)
			error = settimeofday(&now, NULL);
	}
	if (pfd.fd != -1)
		(void)close(pfd.fd);
	return error;
}
