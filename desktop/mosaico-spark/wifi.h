/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_WIFI_H
#define MOSAICO_SPARK_WIFI_H

#include <stddef.h>
#include <stdint.h>

#define WIFI_NETWORKS 24
#define WIFI_PASSWORD 63	/* the longest password */

enum wifi_security { WIFI_OPEN, WIFI_WPA2, WIFI_WPA3, WIFI_OTHER };
enum wifi_join { WIFI_IDLE, WIFI_JOINING, WIFI_JOINED, WIFI_REFUSED };

struct wifi_network {
	uint8_t ssid[32];
	uint8_t length;
	int8_t signal;		/* dBm */
	enum wifi_security security;
};

struct wifi {
	int available;		/* wpa_supplicant answers */
	int connected;
	char name[33];		/* of the current network, for the screen */
	char address[16];
	struct wifi_network networks[WIFI_NETWORKS];
	size_t count;
	int scanning;
	enum wifi_join join;
};

/* All functions ask wpa_supplicant and wait at most a short time. */
extern struct wifi wifi;
void wifi_status(void);
void wifi_scan(uint64_t now);
/* The password is only in the request to wpa_supplicant and, after
 * wifi_remember(), in its configuration file. */
void wifi_join(const struct wifi_network *, const char *password, uint64_t now);
int wifi_remember(void);
void wifi_forget_request(void);
/* Before the program ends: cancel an attempt that still runs. */
void wifi_stop(void);
/* Return 1 after a change. */
int wifi_work(uint64_t now);
/* Milliseconds to the next work, or -1. */
int wifi_wait(uint64_t now);
void wifi_label(const struct wifi_network *, char text[33]);

#endif
