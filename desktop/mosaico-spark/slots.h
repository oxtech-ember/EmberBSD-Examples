/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_SLOTS_H
#define MOSAICO_SPARK_SLOTS_H

#include <stddef.h>
#include <stdint.h>

#include "eqml_input.h"

/* The two connectors of ESP-Mosaico V1.2: H2 at the left and H1 at the right.
 * The contacts, their labels and the rules are from the user guide of
 * Espressif, and the names on the case from its photographs. */
enum side { SIDE_LEFT, SIDE_RIGHT };
enum module { MODULE_NONE, MODULE_CAMERA, MODULE_OTHER, MODULE_UNKNOWN };

/* Read the memory of the module in a slot. The name is empty if the module has
 * no correct description. */
enum module slot_module(enum side, char *name, size_t size);

/* The devices and interfaces that a slot can have. The settings file keeps
 * these numbers, so add new ones only at the end of the table in slots.c. */
enum { PORT_NONE, PORT_CAMERA, PORT_MODULE, PORT_PINS = 6,
	PORT_ADC, PORT_LAST = 10 };
/* The number at an index from zero, or PORT_NONE after the last one. */
int slot_port(enum side, size_t index);
const char *port_name(int);
/* A short name for the tab. */
const char *port_tag(int);
/* Its icon for the tab. */
const struct eqml_bitmap *port_tab_icon(int);
/* Report whether the system works with it: for a module, if it is there. */
int port_live(enum side, int port, enum module);
/* The page of an interface can use its pins. Return 1 if it needs slot_look(). The
 * LED is off outside of these two. */
int slot_open(struct eqml_ui *, enum side, int port);
void slot_close(struct eqml_ui *);
/* Turn the LED on or off. */
void slot_light(struct eqml_ui *);
/* Look at the button or at the voltage. Return 1 after a change. */
int slot_look(struct eqml_ui *);
/* A program that crashed can have left its LED on. */
void slot_reset_pins(void);
/* Give the interfaces of a side, or all about one of them, to Slots.qml. Return
 * -1 after an error. */
int slot_show_list(struct eqml_ui *, enum side);
int slot_show_port(struct eqml_ui *, enum side, int port);

#endif
