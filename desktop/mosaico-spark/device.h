/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_DEVICE_H
#define MOSAICO_SPARK_DEVICE_H

#include <stddef.h>
#include <stdint.h>

/* Percent. Return -1 if the hardware has no such control. */
int device_brightness(int percent);
int device_volume(int percent);
/* The percent are an estimate of the gauge, or -1 if it does not answer. A
 * positive current goes into the battery. */
struct power {
	int percent, milliamps, centivolts;
};
/* Return -1 without the charge or the current. */
int device_power(struct power *);
/* All bytes of the wireless network since the start of the system. */
struct traffic {
	uint64_t sent, received;
};
int device_traffic(struct traffic *);
/* A sleeping radio needs less power, but a frame waits for its next beacon. */
void device_radio_sleep(int on);
/* Stop the whole chip until a touch, the button or the end of the time. The
 * network goes away and comes back. Return 1 after a touch or the button, 0 after
 * the time, or -1 if the kernel cannot do this. now gets the time of the end. */
int device_nap(int seconds, uint64_t *now);
void device_version(char *, size_t);
void device_uptime(char *, size_t);
void device_restart(void);
/* Open the keyboard with the orange button, or return -1. */
int device_button(void);
/* Return nonzero if the button went down since the last call. */
int device_button_pressed(int fd);
/* Open the microphone for mu-law sound, one channel. Return a descriptor that
 * does not wait, or -1. */
int device_microphone(int rate);
/* Open the speaker for linear 16-bit samples, one channel, or return -1. */
int device_speaker(int rate);
/* The same, but write() does not wait. */
int device_beeper(int rate);
/* Wait until the last sound is over. */
int device_drain(int fd);
/* Remove the sound that the speaker has not played. */
void device_silence(int fd);
/* The pins of /etc/gpio.conf, by the numbers of the processor. They are open
 * drain with a pull-up: 0 connects a pin to GND, and 1 leaves it. Return the
 * level or 0, or -1 with errno: EBUSY for a pin of a driver, and another one if
 * the system does not give this pin. */
int device_pin_read(int pin);
int device_pin_write(int pin, int level);
/* The voltage at an analog input in millivolts, or -1 without a driver. The
 * converter does not see more than 2 V. */
#define DEVICE_VOLTAGE_MAX 2000
int device_voltage(int pin);
/* The acceleration in mm/s², see motion.h. Return -1 without a sensor. */
int device_motion(int sample[3]);
/* TLS needs the date. The board has no clock with a battery: the system sets
 * the time when it has the network. */
int device_clock_set(void);

#endif
