/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

/* The control socket of wpa_supplicant: status, scan and a new network. */

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "wifi.h"

#ifndef WIFI_CONTROL
#define WIFI_CONTROL "/var/run/wpa_supplicant/espwifi0"
#endif
#ifndef WIFI_CONFIG
#define WIFI_CONFIG "/etc/wpa_supplicant.conf"
#endif
#ifndef WIFI_OWN
#define WIFI_OWN "/var/run/spark-wifi"
#endif
#define ANSWER_MS 400
#define KNOWN 32
#define SCAN_MS 1500		/* between two looks at the results */
#define SCANS 3
#define JOIN_MS 25000
#define NEVER UINT64_MAX

struct wifi wifi;
static struct {
	int id, before;		/* the new network, and the last one */
	uint64_t until, look_at, scan_at;
	int scans, forget;
	int known[KNOWN], known_count;	/* enabled before the attempt */
	struct wifi_network network;
	char password[WIFI_PASSWORD + 1];
} job = { .id = -1, .before = -1, .look_at = NEVER, .scan_at = NEVER };

/* Send one request. Return the length of the answer, or -1. */
static ssize_t
request(const char *text, char *answer, size_t size)
{
	struct sockaddr_un own = { .sun_family = AF_UNIX };
	struct sockaddr_un peer = { .sun_family = AF_UNIX };
	struct pollfd pfd;
	ssize_t length = -1;
	const int s = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);

	if (s == -1)
		return -1;
	(void)snprintf(own.sun_path, sizeof(own.sun_path),
	    WIFI_OWN ".%ld", (long)getpid());
	(void)snprintf(peer.sun_path, sizeof(peer.sun_path), "%s", WIFI_CONTROL);
	(void)unlink(own.sun_path);
	pfd = (struct pollfd){ .fd = s, .events = POLLIN };
	if (bind(s, (struct sockaddr *)&own, sizeof(own)) == 0 &&
	    connect(s, (struct sockaddr *)&peer, sizeof(peer)) == 0 &&
	    send(s, text, strlen(text), 0) != -1 &&
	    poll(&pfd, 1, ANSWER_MS) == 1)
		length = recv(s, answer, size - 1, 0);
	(void)close(s);
	(void)unlink(own.sun_path);
	answer[length > 0 ? length : 0] = '\0';
	return length;
}

/* Return zero if the answer is OK. */
static int
command(const char *text)
{
	char answer[64];

	return request(text, answer, sizeof(answer)) > 0 &&
	    strncmp(answer, "OK", 2) == 0 ? 0 : -1;
}

/* Find "name=" at the start of a line. */
static const char *
field(const char *text, const char *name)
{
	const size_t length = strlen(name);

	while (text != NULL && *text != '\0') {
		if (strncmp(text, name, length) == 0 && text[length] == '=')
			return text + length + 1;
		text = strchr(text, '\n');
		if (text != NULL)
			text++;
	}
	return NULL;
}

static int
hex(char c)
{
	return c >= '0' && c <= '9' ? c - '0' :
	    c >= 'a' && c <= 'f' ? c - 'a' + 10 :
	    c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* wpa_supplicant writes a name with \xNN, \\, \", \e, \n, \r and \t. */
static int
decode_name(const char *text, struct wifi_network *n)
{
	static const char from[] = "\\\"enrt", to[] = "\\\"\033\n\r\t";

	n->length = 0;
	while (*text != '\0' && *text != '\n') {
		int c = (unsigned char)*text++;

		if (c == '\\') {
			const char *known = *text == '\0' ? NULL :
			    strchr(from, *text);

			if (known != NULL) {
				c = to[known - from];
				text++;
			} else if (*text == 'x' && hex(text[1]) >= 0 &&
			    hex(text[2]) >= 0) {
				c = hex(text[1]) << 4 | hex(text[2]);
				text += 3;
			} else {
				return -1;
			}
		}
		if (n->length == sizeof(n->ssid))
			return -1;
		n->ssid[n->length++] = (uint8_t)c;
	}
	return 0;
}

/* The bytes of a name can be anything. Show control characters as '?'. */
void
wifi_label(const struct wifi_network *n, char text[33])
{
	for (size_t i = 0; i < n->length; i++)
		text[i] = n->ssid[i] < 0x20 || n->ssid[i] == 0x7f ? '?' :
		    (char)n->ssid[i];
	text[n->length] = '\0';
}

/* "bssid \t frequency \t signal \t flags \t name" */
static int
parse_result(char *line, struct wifi_network *n)
{
	char *part[5];
	long signal;

	for (int i = 0; i < 5; i++) {
		part[i] = line;
		if (i == 4)
			break;
		line = strchr(line, '\t');
		if (line == NULL)
			return -1;
		*line++ = '\0';
	}
	signal = strtol(part[2], NULL, 10);
	n->signal = (int8_t)(signal < -127 ? -127 : signal > 0 ? 0 : signal);
	n->security = strstr(part[3], "EAP") != NULL &&
	    strstr(part[3], "PSK") == NULL && strstr(part[3], "SAE") == NULL ?
	    WIFI_OTHER : strstr(part[3], "SAE") != NULL ? WIFI_WPA3 :
	    strstr(part[3], "WPA2-PSK") != NULL ||
	    strstr(part[3], "RSN-PSK") != NULL ? WIFI_WPA2 :
	    strstr(part[3], "WPA") != NULL || strstr(part[3], "WEP") != NULL ||
	    strstr(part[3], "OWE") != NULL ? WIFI_OTHER : WIFI_OPEN;
	/* A hidden network has no name or a name of zeros. */
	return decode_name(part[4], n) == 0 && n->length != 0 &&
	    n->ssid[0] != 0 ? 0 : -1;
}

void
wifi_status(void)
{
	char answer[1024];
	const char *value;
	struct wifi_network n;

	wifi.available = request("STATUS", answer, sizeof(answer)) > 0;
	value = field(answer, "wpa_state");
	wifi.connected = value != NULL && strncmp(value, "COMPLETED", 9) == 0;
	wifi.name[0] = wifi.address[0] = '\0';
	if (!wifi.connected)
		return;
	value = field(answer, "ssid");
	if (value != NULL && decode_name(value, &n) == 0)
		wifi_label(&n, wifi.name);
	value = field(answer, "ip_address");
	if (value != NULL)
		(void)snprintf(wifi.address, sizeof(wifi.address), "%.*s",
		    (int)strcspn(value, "\n"), value);
}

static int
current_id(const char *answer)
{
	const char *value = field(answer, "id");

	return value == NULL ? -1 : (int)strtol(value, NULL, 10);
}

/* Keep the strongest signal for each name, the strongest name first. */
static void
take_results(char *text)
{
	char *line = strchr(text, '\n'), *end;
	size_t i, at;

	wifi.count = 0;
	for (; line != NULL && line[1] != '\0'; line = end) {
		struct wifi_network n = { .length = 0 };

		end = strchr(++line, '\n');
		if (end != NULL)
			*end = '\0';
		if (parse_result(line, &n) == -1)
			continue;
		for (i = 0; i < wifi.count; i++)
			if (wifi.networks[i].length == n.length &&
			    memcmp(wifi.networks[i].ssid, n.ssid, n.length) == 0)
				break;
		if (i == wifi.count) {
			if (i == WIFI_NETWORKS)
				i--; /* the weakest one */
			else
				wifi.networks[wifi.count++].signal = -128;
		}
		if (n.signal <= wifi.networks[i].signal)
			continue;
		for (at = i; at > 0 && wifi.networks[at - 1].signal < n.signal;
		    at--)
			wifi.networks[at] = wifi.networks[at - 1];
		wifi.networks[at] = n;
	}
}

void
wifi_scan(uint64_t now)
{
	if (wifi.scanning || wifi.join == WIFI_JOINING)
		return;
	/* FAIL-BUSY: another scan runs, and its results are as good. */
	(void)command("SCAN");
	wifi.scanning = 1;
	job.scans = 0;
	job.scan_at = now + SCAN_MS;
}

static int
set(const char *name, const char *value)
{
	char text[256];
	int error;

	(void)snprintf(text, sizeof(text), "SET_NETWORK %d %s %s", job.id, name,
	    value);
	error = command(text);
	explicit_memset(text, 0, sizeof(text));
	return error;
}

static void
hex_name(const struct wifi_network *n, char text[65])
{
	for (size_t i = 0; i < n->length; i++)
		(void)snprintf(text + 2 * i, 3, "%02x", n->ssid[i]);
}

void
wifi_forget_request(void)
{
	/* An attempt needs its number until the end. */
	job.forget = wifi.join == WIFI_JOINING;
	if (job.forget)
		return;
	explicit_memset(job.password, 0, sizeof(job.password));
	job.id = -1;
	wifi.join = WIFI_IDLE;
}

/* SELECT_NETWORK disables all other networks. Keep the list of the enabled
 * ones: the owner can have disabled some. Return -1 if it is not complete. */
static int
list_known(void)
{
	char *text = malloc(4096);
	const char *line;

	job.known_count = 0;
	if (text == NULL || request("LIST_NETWORKS", text, 4096) <= 0 ||
	    strncmp(text, "network id", 10) != 0) {
		free(text);
		return -1;
	}
	line = strchr(text, '\n');
	while (line != NULL && isdigit((unsigned char)line[1]) &&
	    job.known_count < KNOWN) {
		const char *next = strchr(++line, '\n');
		const size_t length = next == NULL ? strlen(line) :
		    (size_t)(next - line);
		const char *flags = line + length;

		/* The flags are after the last tab. */
		while (flags > line && flags[-1] != '\t')
			flags--;
		if (strnstr(flags, "[DISABLED]",
		    (size_t)(line + length - flags)) == NULL)
			job.known[job.known_count++] =
			    (int)strtol(line, NULL, 10);
		line = next;
	}
	/* A full answer ends with an empty line. */
	const int complete = line != NULL && line[1] == '\0';

	free(text);
	return complete ? 0 : -1;
}

static void
enable_known(void)
{
	char text[32];

	for (int i = 0; i < job.known_count; i++) {
		(void)snprintf(text, sizeof(text), "ENABLE_NETWORK %d",
		    job.known[i]);
		(void)command(text);
	}
}

/* Remove the new network and let wpa_supplicant select a known one again. */
static void
refuse(void)
{
	char text[32];

	if (job.id != -1) {
		(void)snprintf(text, sizeof(text), "REMOVE_NETWORK %d", job.id);
		(void)command(text);
	}
	enable_known();
	if (job.before != -1)
		(void)command("REASSOCIATE");
	explicit_memset(job.password, 0, sizeof(job.password));
	job.id = -1;
	job.look_at = NEVER;
	wifi.join = WIFI_REFUSED;
}

void
wifi_join(const struct wifi_network *n, const char *password, uint64_t now)
{
	char answer[1024], value[80];
	int error;

	wifi.join = WIFI_JOINING;
	wifi.scanning = job.forget = 0;
	job.scan_at = NEVER;
	job.id = job.before = -1;
	if (request("STATUS", answer, sizeof(answer)) > 0)
		job.before = current_id(answer);
	job.network = *n;
	(void)snprintf(job.password, sizeof(job.password), "%s", password);
	if (list_known() == -1) {
		/* Nothing changed until now, so there is nothing to undo. */
		job.known_count = 0;
		job.before = -1;
		refuse();
		return;
	}
	if (request("ADD_NETWORK", answer, sizeof(answer)) <= 0 ||
	    !isdigit((unsigned char)answer[0])) {
		refuse();
		return;
	}
	job.id = (int)strtol(answer, NULL, 10);
	hex_name(n, value);
	error = set("ssid", value);
	(void)snprintf(value, sizeof(value), "\"%s\"", password);
	if (n->security == WIFI_WPA3)
		error |= set("key_mgmt", "SAE") | set("ieee80211w", "2") |
		    set("sae_password", value);
	else if (n->security == WIFI_WPA2)
		error |= set("key_mgmt", "WPA-PSK") | set("psk", value);
	else
		error |= set("key_mgmt", "NONE");
	explicit_memset(value, 0, sizeof(value));
	(void)snprintf(value, sizeof(value), "SELECT_NETWORK %d", job.id);
	if (error != 0 || command(value) != 0) {
		refuse();
		return;
	}
	job.until = now + JOIN_MS;
	job.look_at = now + 1000;
}

/* An attempt disables the known networks, so somebody must end it. */
void
wifi_stop(void)
{
	if (wifi.join == WIFI_JOINING)
		refuse();
}

/* Add the network to the configuration. The file keeps its owner and mode,
 * and it is complete at each moment. */
int
wifi_remember(void)
{
	static const char temporary[] = WIFI_CONFIG ".new";
	char name[65] = "", buffer[512], boxes[2][512];
	struct stat st;
	FILE *in = NULL, *out = NULL;
	size_t count;
	int fd, error = -1;

	if (wifi.join != WIFI_JOINED || stat(WIFI_CONFIG, &st) == -1)
		return -1;
	(void)unlink(temporary);
	fd = open(temporary, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
	if (fd == -1)
		return -1;
	in = fopen(WIFI_CONFIG, "r");
	out = fdopen(fd, "w");
	if (in == NULL || out == NULL)
		goto done;
	/* These buffers get passwords, so clear them at the end. */
	(void)setvbuf(in, boxes[0], _IOFBF, sizeof(boxes[0]));
	(void)setvbuf(out, boxes[1], _IOFBF, sizeof(boxes[1]));
	while ((count = fread(buffer, 1, sizeof(buffer), in)) > 0)
		if (fwrite(buffer, 1, count, out) != count)
			goto done;
	hex_name(&job.network, name);
	(void)fprintf(out, "\nnetwork={\n    ssid=%s\n", name);
	if (job.network.security == WIFI_WPA3)
		(void)fprintf(out, "    key_mgmt=SAE\n    ieee80211w=2\n"
		    "    sae_password=\"%s\"\n", job.password);
	else if (job.network.security == WIFI_WPA2)
		(void)fprintf(out, "    key_mgmt=WPA-PSK\n    psk=\"%s\"\n",
		    job.password);
	else
		(void)fprintf(out, "    key_mgmt=NONE\n");
	(void)fprintf(out, "}\n");
	if (ferror(in) || fflush(out) != 0 || ferror(out) ||
	    fchown(fd, st.st_uid, st.st_gid) == -1 ||
	    fchmod(fd, st.st_mode & 0600) == -1 || fsync(fd) == -1)
		goto done;
	error = rename(temporary, WIFI_CONFIG);
done:
	explicit_memset(buffer, 0, sizeof(buffer));
	if (in != NULL)
		(void)fclose(in);
	if (out != NULL)
		(void)fclose(out);
	else
		(void)close(fd);
	explicit_memset(boxes, 0, sizeof(boxes));
	if (error != 0)
		(void)unlink(temporary);
	wifi_forget_request();
	return error;
}

int
wifi_wait(uint64_t now)
{
	const uint64_t at = job.scan_at < job.look_at ? job.scan_at :
	    job.look_at;

	return at == NEVER ? -1 : at <= now ? 0 : (int)(at - now);
}

int
wifi_work(uint64_t now)
{
	int changed = 0;

	if (now >= job.scan_at) {
		char *text = malloc(8192);

		if (text != NULL && request("SCAN_RESULTS", text, 8192) > 0)
			take_results(text);
		free(text);
		job.scan_at = now + SCAN_MS;
		if (++job.scans == SCANS) {
			job.scan_at = NEVER;
			wifi.scanning = 0;
		}
		changed = 1;
	}
	if (now >= job.look_at) {
		char answer[1024];

		job.look_at = now + 700;
		if (request("STATUS", answer, sizeof(answer)) > 0 &&
		    field(answer, "wpa_state") != NULL &&
		    strncmp(field(answer, "wpa_state"), "COMPLETED", 9) == 0 &&
		    current_id(answer) == job.id) {
			job.look_at = NEVER;
			/* Keep the known networks for the time after this one. */
			enable_known();
			wifi.join = WIFI_JOINED;
			wifi_status();
		} else if (now >= job.until) {
			refuse();
		}
		if (wifi.join != WIFI_JOINING && job.forget)
			wifi_forget_request();
		changed = 1;
	}
	return changed;
}
