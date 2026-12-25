/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_SLOTS_H
#define MOSAICO_SPARK_SLOTS_H

#include <stddef.h>
#include <stdint.h>

#include "panel.h"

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
enum { PORT_NONE, PORT_CAMERA, PORT_MODULE, PORT_LAST = 10 };
/* The number at an index from zero, or PORT_NONE after the last one. */
int slot_port(enum side, size_t index);
const char *port_name(int);
const char *port_use(int);
/* A short name for the tab. */
const char *port_tag(int);
enum icon port_icon(int);
/* Report whether the system works with it: for a module, if it is there. */
int port_live(int, enum module);
/* Draw the warning, the plan of the connection, the notes and the state from
 * the row y. Return the row after them. */
int slot_draw_port(enum side, int port, int y);
/* The case with its orange button. */
int slot_draw_button(int y);

#endif
