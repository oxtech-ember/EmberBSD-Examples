/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/audioio.h>
#include <sys/envsys.h>
#include <sys/gpio.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/sysctl.h>
#include <sys/utsname.h>
#include <sys/wait.h>

#include <dev/wscons/wsconsio.h>

#include <net/if.h>
#include <net/if_ether.h>
#include <net/if_media.h>
#include <net80211/ieee80211.h>
#include <net80211/ieee80211_ioctl.h>

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "device.h"
#include "translate.h"

#define RADIO "espwifi0"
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

/* Return the number of a sensor, or -1. It does not change while the system
 * runs. */
static int
find_sensor(int fd, const char *name)
{
	for (unsigned int i = 0;; i++) {
		envsys_basic_info_t info = { .sensor = i };

		if (ioctl(fd, ENVSYS_GTREINFO, &info) == -1 ||
		    (info.validflags & ENVSYS_FVALID) == 0)
			return -1;
		if (strcmp(info.desc, name) == 0)
			return (int)i;
	}
}

static int
read_sensor(int fd, int number, int *value)
{
	envsys_tre_data_t data = { .sensor = (unsigned int)number };

	if (number == -1 || ioctl(fd, ENVSYS_GTREDATA, &data) == -1 ||
	    (data.validflags & ENVSYS_FCURVALID) == 0)
		return -1;
	*value = data.cur.data_s;
	return 0;
}

int
device_power(struct power *power)
{
	static const char *const names[3] = { "battery charge",
	    "battery current", "battery voltage" };
	static int numbers[3] = { -1, -1, -1 };
	int values[3] = { -1, 0, 0 }, result[3] = { -1, -1, -1 };
	const int fd = open("/dev/sysmon", O_RDONLY | O_CLOEXEC);

	for (int i = 0; fd != -1 && i < 3; i++) {
		if (numbers[i] == -1)
			numbers[i] = find_sensor(fd, names[i]);
		result[i] = read_sensor(fd, numbers[i], &values[i]);
	}
	if (fd != -1)
		(void)close(fd);
	power->percent = values[0];
	power->milliamps = values[1] / 1000;
	power->centivolts = (values[2] + 5000) / 10000;
	return result[0] == -1 || result[1] == -1 ? -1 : 0;
}

int
device_voltage(int pin)
{
	static int last, number = -1;
	const int fd = open("/dev/sysmon", O_RDONLY | O_CLOEXEC);
	char name[16];
	int value, error;

	if (fd == -1)
		return -1;
	if (number == -1 || pin != last) {
		(void)snprintf(name, sizeof(name), "GPIO%d", pin);
		number = find_sensor(fd, name);
		last = pin;
	}
	error = read_sensor(fd, number, &value);
	(void)close(fd);
	return error == -1 ? -1 : (value + 500) / 1000;
}

int
device_traffic(struct traffic *traffic)
{
	struct ifdatareq request;
	const int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	int error;

	if (fd == -1)
		return -1;
	memset(&request, 0, sizeof(request));
	(void)strlcpy(request.ifdr_name, RADIO, sizeof(request.ifdr_name));
	error = ioctl(fd, SIOCGIFDATA, &request);
	(void)close(fd);
	traffic->sent = request.ifdr_data.ifi_obytes;
	traffic->received = request.ifdr_data.ifi_ibytes;
	return error;
}

void
device_radio_sleep(int on)
{
	struct ieee80211_power power;
	const int fd = socket(AF_INET, SOCK_DGRAM | SOCK_CLOEXEC, 0);

	if (fd == -1)
		return;
	memset(&power, 0, sizeof(power));
	(void)strlcpy(power.i_name, RADIO, sizeof(power.i_name));
	if (ioctl(fd, SIOCG80211POWER, &power) != -1 &&
	    power.i_enabled != on) {
		power.i_enabled = on;
		(void)ioctl(fd, SIOCS80211POWER, &power);
	}
	(void)close(fd);
}

int
device_nap(int seconds, uint64_t *now)
{
	struct timespec t;
	char end[8] = "";
	size_t size = sizeof(end);

	if (sysctlbyname("machdep.sleep", NULL, NULL, &seconds,
	    sizeof(seconds)) == -1)
		return -1;
	if (clock_gettime(CLOCK_MONOTONIC, &t) == 0)
		*now = (uint64_t)t.tv_sec * 1000 + (uint64_t)t.tv_nsec / 1000000;
	return sysctlbyname("machdep.wakeup", end, &size, NULL, 0) == 0 &&
	    strncmp(end, "pin", size) == 0;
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
		(void)snprintf(text, size, translate("Device", "%ld min"),
		    minutes);
	else
		(void)snprintf(text, size, translate("Device", "%ld h %ld min"),
		    minutes / 60,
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
device_button(void)
{
	return open("/dev/wskbd0", O_RDONLY | O_NONBLOCK | O_CLOEXEC);
}

int
device_button_pressed(int fd)
{
	struct wscons_event events[8];
	ssize_t length;
	int pressed = 0;

	while ((length = read(fd, events, sizeof(events))) > 0)
		for (size_t i = 0; i < (size_t)length / sizeof(events[0]); i++)
			pressed |= events[i].type == WSCONS_EVENT_KEY_DOWN;
	return pressed;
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

static int
open_speaker(int rate, int flags)
{
	struct audio_info info;
	const int fd = open("/dev/audio0", O_WRONLY | O_CLOEXEC | flags);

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
device_speaker(int rate)
{
	return open_speaker(rate, 0);
}

int
device_beeper(int rate)
{
	return open_speaker(rate, O_NONBLOCK);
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
device_motion(int sample[3])
{
	static const char *const names[3] = { "accel X (um/s^2)",
	    "accel Y (um/s^2)", "accel Z (um/s^2)" };
	static int numbers[3] = { -1, -1, -1 };
	const int fd = open("/dev/sysmon", O_RDONLY | O_CLOEXEC);
	int value, i;

	for (i = 0; fd != -1 && i < 3; i++) {
		if (numbers[i] == -1)
			numbers[i] = find_sensor(fd, names[i]);
		if (read_sensor(fd, numbers[i], &value) == -1)
			break;
		sample[i] = value / 1000;
	}
	if (fd != -1)
		(void)close(fd);
	return fd != -1 && i == 3 ? 0 : -1;
}

static int
pin_request(unsigned long request, void *data)
{
	const int fd = open("/dev/gpio0", O_RDWR | O_CLOEXEC);
	int error;

	if (fd == -1)
		return -1;
	error = ioctl(fd, request, data) == -1 ? errno : 0;
	(void)close(fd);
	errno = error;
	return error == 0 ? 0 : -1;
}

int
device_pin_read(int pin)
{
	struct gpio_req request = { .gp_pin = pin };

	return pin_request(GPIOREAD, &request) == -1 ? -1 : request.gp_value;
}

int
device_pin_write(int pin, int level)
{
	struct gpio_req request = { .gp_pin = pin, .gp_value = level };

	return pin_request(GPIOWRITE, &request);
}

int
device_clock_set(void)
{
	return time(NULL) >= BUILT;
}
