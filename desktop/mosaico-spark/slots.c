/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <dev/i2c/i2c_io.h>

#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "colors.h"
#include "device.h"
#include "mosaico-spark.h"
#include "slots.h"
#include "translate.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define PINS 20
#define LED 11			/* the contacts of the page about pins */
#define KEY 12
#define BOTH (1U << SIDE_LEFT | 1U << SIDE_RIGHT)

/* The memory of a module: the first section of the description, version 1, in
 * mosaico_module_mgr of esp-mosaico-bsp. */
#define MEMORY 0x50		/* at the left; one more at the right */
#define TYPE 0x03
#define NAME 0x14
#define NAME_SIZE 32
#define CRC 0x34
#define SECTION (CRC + 2)
#define TYPE_CAMERA 0x07

static int
read_memory(int fd, enum side side, uint8_t data[SECTION])
{
	for (uint8_t at = 0; at < SECTION;) {
		const uint8_t offset = at;
		const size_t size = SECTION - at < 16 ? SECTION - at : 16;
		const i2c_ioctl_exec_t read = {
			.iie_op = I2C_OP_READ_WITH_STOP,
			.iie_addr = (i2c_addr_t)(MEMORY + side),
			.iie_cmd = &offset, .iie_cmdlen = 1,
			.iie_buf = data + at, .iie_buflen = size };

		if (ioctl(fd, I2C_IOCTL_EXEC, &read) == -1)
			return -1;
		at = (uint8_t)(at + size);
	}
	return 0;
}

static unsigned int
crc16(const uint8_t *data, size_t size)
{
	unsigned int crc = 0xffff;

	while (size-- > 0) {
		crc ^= *data++;
		for (int i = 0; i < 8; i++)
			crc = crc >> 1 ^ (crc & 1 ? 0xa001 : 0);
	}
	return crc;
}

enum module
slot_module(enum side side, char *name, size_t size)
{
	static const char *const buses[] = { "/dev/iic0", "/dev/iic1" };
	uint8_t data[SECTION];
	int found = 0;

	name[0] = '\0';
	/* Nothing on the bus inside the case has these addresses. */
	for (size_t i = 0; i < COUNT(buses) && !found; i++) {
		const int fd = open(buses[i], O_RDWR | O_CLOEXEC);

		if (fd == -1)
			continue;
		found = read_memory(fd, side, data) == 0;
		(void)close(fd);
	}
	if (!found)
		return MODULE_NONE;
	if (memcmp(data, "ESP", 3) != 0 || crc16(data, CRC) !=
	    (data[CRC] | (unsigned int)data[CRC + 1] << 8))
		return MODULE_UNKNOWN;
	(void)snprintf(name, size, "%.*s", NAME_SIZE, (char *)data + NAME);
	return data[TYPE] == TYPE_CAMERA ? MODULE_CAMERA : MODULE_OTHER;
}

/* The contacts from 1 to 20 with the names on the case. The case has one name,
 * UART, for two contacts, and here each has its own. */
static const char *const labels[2][PINS] = {
	{ "55", "53", "19", "48", "18", "13", "17", "12", "16", "14", "15", "4",
	    "33", "1", "34", "0", "IN", "5V", "3V", "GND" },
	{ "CODEC", "46", "CODEC", "47", "CODEC", "11", "CODEC", "10", "CODEC",
	    "39", "38", "5", "RX", "1", "TX", "0", "IN", "5V", "3V", "GND" }
};

struct wire {
	uint8_t pin;
	uint16_t color;
	const char *end;	/* at the other device */
};
enum drawing { WIRES, CAMERA_PLAN, MODULE_PLAN };
/* In the order of listIcons and tabIcons in Spark.qml. */
enum icon { ICON_CAMERA, ICON_CHIP, ICON_PLUG, ICON_BUTTON, ICON_MIND,
	ICON_SPEAKER, ICON_BATTERY, ICON_COUNT };

static const struct port {
	const char *name, *tag, *use, *state;
	int works;		/* now, with this system */
	enum icon icon;
	unsigned int sides;
	enum drawing drawing;
	const char *device;
	struct wire wires[2][5];
	const char *notes;
} ports[PORT_LAST] = {
	{ QT_TRANSLATE_NOOP("Slots", "Camera"),
	    QT_TRANSLATE_NOOP("Slots", "CAM"),
	    QT_TRANSLATE_NOOP("Slots", "A ready module, only at the left"),
	    QT_TRANSLATE_NOOP("Slots", "works"),
	    1, ICON_CAMERA,
	    1U << SIDE_LEFT, CAMERA_PLAN, NULL, { { { 0 } } },
	    QT_TRANSLATE_NOOP("Slots", "The orange lens looks at you, and the\n"
	    "flash LEDs look away from you.\n"
	    "The camera uses the full left slot.") },
	{ QT_TRANSLATE_NOOP("Slots", "Interaction module"),
	    QT_TRANSLATE_NOOP("Slots", "MOD"),
	    QT_TRANSLATE_NOOP("Slots", "Light, motion, infrared, buttons"),
	    QT_TRANSLATE_NOOP("Slots", "I see it, but cannot control it yet"),
	    0, ICON_CHIP, BOTH, MODULE_PLAN, NULL,
	    { { { 0 } } },
	    QT_TRANSLATE_NOOP("Slots", "It fits both sides. The light sensor\n"
	    "(yellow) is at the top at the right side,\n"
	    "and at the bottom at the left one.") },
	{ "I²C", "I²C", QT_TRANSLATE_NOOP("Slots", "Sensors and small screens"),
	    QT_TRANSLATE_NOOP("Slots", "the bus is on, /dev/iic"),
	    1, ICON_CHIP, BOTH, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "3.3 V sensor"),
	    { { { 19, ORANGE, "VCC" },
	    { 20, MUTED, "GND" },
	    { 16, MINT, "SDA" }, { 14, SKY, "SCL" } },
	    { { 19, ORANGE, "VCC" }, { 20, MUTED, "GND" },
	    { 16, MINT, "SDA" }, { 14, SKY, "SCL" } } },
	    QT_TRANSLATE_NOOP("Slots",
	    "Both sides share one bus. The memories of\n"
	    "the modules use the addresses 50 and 51.") },
	{ "UART", "UART",
	    QT_TRANSLATE_NOOP("Slots", "A console and other boards"),
	    QT_TRANSLATE_NOOP("Slots", "the system log uses it, 115200"), 1,
	    ICON_PLUG, 1U << SIDE_RIGHT, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "3.3 V adapter"),
	    { { { 0 } }, { { 15, MINT, "RX" },
	    { 13, SKY, "TX" },
	    { 20, MUTED, "GND" } } },
	    QT_TRANSLATE_NOOP("Slots",
	    "Cross the wires: TX to RX, and RX to TX.\n"
	    "Do not connect the power of the adapter.\n"
	    "The case says UART: TX is nearer to IN.") },
	{ QT_TRANSLATE_NOOP("Slots", "USB for debugging"), "USB",
	    QT_TRANSLATE_NOOP("Slots", "Serial/JTAG of the processor"),
	    QT_TRANSLATE_NOOP("Slots", "the system does not turn it on"),
	    0, ICON_PLUG, 1U << SIDE_LEFT, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "USB cable"),
	    { { { 13, SKY, "D−" }, { 15, MINT, "D+" },
	    { 20, MUTED, "GND" } },
	    { { 0 } } },
	    QT_TRANSLATE_NOOP("Slots", "Do not use the red wire (+5 V).\n"
	    "It does not work with the camera module,\n"
	    "which needs the same pins.") },
	{ QT_TRANSLATE_NOOP("Slots", "Digital pins"), "GPIO",
	    QT_TRANSLATE_NOOP("Slots", "Buttons, LEDs, relays"),
	    QT_TRANSLATE_NOOP("Slots", "works, /dev/gpio0"),
	    1, ICON_BUTTON, BOTH, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "LED, button"),
	    { { { 19, ORANGE, "3.3 V" },
	    { LED, MINT, QT_TRANSLATE_NOOP("Slots", "LED, 330 Ω") },
	    { KEY, SKY, QT_TRANSLATE_NOOP("Slots", "button") },
	    { 20, MUTED, "GND" } },
	    { { 19, ORANGE, "3.3 V" },
	    { LED, MINT, QT_TRANSLATE_NOOP("Slots", "LED, 330 Ω") },
	    { KEY, SKY, QT_TRANSLATE_NOOP("Slots", "button") },
	    { 20, MUTED, "GND" } } },
	    QT_TRANSLATE_NOOP("Slots",
	    "The LED with 330 Ω is between 3V and the\n"
	    "pin, the button between the pin and GND.\n"
	    "Relays and motors need a driver.") },
	{ QT_TRANSLATE_NOOP("Slots", "Analog input"), "ADC",
	    QT_TRANSLATE_NOOP("Slots", "Measure a voltage"),
	    QT_TRANSLATE_NOOP("Slots", "works, /dev/sysmon"),
	    1, ICON_MIND, BOTH, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "Potentiometer"),
	    { { { 19, ORANGE, QT_TRANSLATE_NOOP("Slots", "top") },
	    { 1, MINT, QT_TRANSLATE_NOOP("Slots", "wiper") },
	    { 20, MUTED, QT_TRANSLATE_NOOP("Slots", "bottom") } },
	    { { 19, ORANGE, QT_TRANSLATE_NOOP("Slots", "top") },
	    { 2, MINT, QT_TRANSLATE_NOOP("Slots", "wiper") },
	    { 20, MUTED, QT_TRANSLATE_NOOP("Slots", "bottom") } } },
	    QT_TRANSLATE_NOOP("Slots",
	    "It sees 0 to 2 V, and up to 3.3 V is safe.\n"
	    "For the full turn of 10 kΩ, put 6.8 kΩ\n"
	    "between 3V and the top.") },
	{ QT_TRANSLATE_NOOP("Slots", "Analog output"), "DAC",
	    QT_TRANSLATE_NOOP("Slots", "A voltage from 0 to 3.3 V"),
	    QT_TRANSLATE_NOOP("Slots", "no driver yet"),
	    0, ICON_SPEAKER, BOTH, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "Amplifier input"),
	    { { { 12, MINT, QT_TRANSLATE_NOOP("Slots", "signal") },
	    { 20, MUTED, "GND" } },
	    { { 12, MINT, QT_TRANSLATE_NOOP("Slots", "signal") },
	    { 20, MUTED, "GND" } } },
	    QT_TRANSLATE_NOOP("Slots", "Do not connect a speaker directly:\n"
	    "it needs an amplifier.") },
	{ QT_TRANSLATE_NOOP("Slots", "Touch"), "TCH",
	    QT_TRANSLATE_NOOP("Slots", "A pad in place of a button"),
	    QT_TRANSLATE_NOOP("Slots", "no driver yet"),
	    0, ICON_BUTTON,
	    BOTH, WIRES, QT_TRANSLATE_NOOP("Slots", "Pad"),
	    { { { 6, MINT, QT_TRANSLATE_NOOP("Slots", "foil") } },
	    { { 6, MINT, QT_TRANSLATE_NOOP("Slots", "foil") } } },
	    QT_TRANSLATE_NOOP("Slots", "One wire is enough, and a short one\n"
	    "is better.") },
	{ QT_TRANSLATE_NOOP("Slots", "Power"),
	    QT_TRANSLATE_NOOP("Slots", "5 V"),
	    QT_TRANSLATE_NOOP("Slots", "Input 5 V, outputs 5 and 3.3 V"),
	    QT_TRANSLATE_NOOP("Slots", "works"), 1,
	    ICON_BATTERY,
	    BOTH, WIRES, QT_TRANSLATE_NOOP("Slots", "5 V supply"),
	    { { { 17, ORANGE, QT_TRANSLATE_NOOP("Slots", "+5 V") },
	    { 20, MUTED, "−" } },
	    { { 17, ORANGE, QT_TRANSLATE_NOOP("Slots", "+5 V") },
	    { 20, MUTED, "−" } } },
	    QT_TRANSLATE_NOOP("Slots", "IN is the only input, exactly 5 V.\n"
	    "3V and 5V are outputs for modules:\n"
	    "do not connect a supply to them.") },
};

static const struct port *
find_port(int port)
{
	return &ports[port >= 1 && port <= PORT_LAST ? port - 1 : 0];
}

int
slot_port(enum side side, size_t index)
{
	for (int i = 0; i < PORT_LAST; i++)
		if ((ports[i].sides & 1U << side) != 0 && index-- == 0)
			return i + 1;
	return PORT_NONE;
}

const char *
port_name(int port)
{
	return translate("Slots", find_port(port)->name);
}

const char *
port_tag(int port)
{
	return translate("Slots", find_port(port)->tag);
}

/* The number of the processor for a contact with a number on the case. */
static int
pin_of(enum side side, int contact)
{
	return atoi(labels[side][contact - 1]);
}

static int
voltage_pin(enum side side)
{
	return pin_of(side, side == SIDE_LEFT ? 1 : 2);
}

int
port_live(enum side side, int port, enum module module)
{
	if (port == PORT_PINS)
		return device_pin_read(pin_of(side, LED)) != -1;
	if (port == PORT_ADC)
		return device_voltage(voltage_pin(side)) != -1;
	return port == PORT_CAMERA ? module == MODULE_CAMERA :
	    port == PORT_MODULE ? module == MODULE_OTHER :
	    find_port(port)->works;
}

#define N(name) eqml_spark_node_##name
#define P(name) eqml_spark_property_##name
#define T(name) eqml_spark_text_##name

_Static_assert((int)eqml_spark_count_listIcons == (int)ICON_COUNT &&
    (int)eqml_spark_count_tabIcons == (int)ICON_COUNT, "Spark.qml has other icons");

static const struct eqml_bitmap *
picture(size_t first, size_t step, int port)
{
	return eqml_spark.program->nodes[first + step *
	    (size_t)find_port(port)->icon].bitmap;
}

const struct eqml_bitmap *
port_tab_icon(int port)
{
	return picture(N(tabIcons_item), eqml_spark_step_tabIcons, port);
}

static struct {
	int open, error, lit, pressed, led, key;
} pins;

static struct {
	int open, pin, millivolts;
} meter;

static int
look_at_button(struct eqml_ui *ui)
{
	const int pressed = pins.open && device_pin_read(pins.key) == 0;

	if (pressed == pins.pressed)
		return 0;
	pins.pressed = pressed;
	(void)eqml_ui_set_int(ui, P(pinPressed), pressed);
	return 1;
}

/* A smaller change is noise, and does not need a new picture. */
#define VOLTAGE_STEP 8

static int
look_at_voltage(struct eqml_ui *ui)
{
	const int now = device_voltage(meter.pin);
	const int full = now > DEVICE_VOLTAGE_MAX - VOLTAGE_STEP;
	char text[32];

	if (now == meter.millivolts || (now != -1 && meter.millivolts != -1 &&
	    abs(now - meter.millivolts) < VOLTAGE_STEP))
		return 0;
	meter.millivolts = now;
	(void)snprintf(text, sizeof(text), now == -1 ?
	    translate("Slots", "no answer") : full ?
	    translate("Slots", "2 V or more") :
	    translate("Slots", "%d.%02d V"), (now + 5) / 1000,
	    (now + 5) % 1000 / 10);
	(void)eqml_ui_set_int(ui, P(meterMillivolts), now == -1 ? 0 : now);
	(void)eqml_ui_set(ui, T(meterText), text);
	return 1;
}

void
slot_reset_pins(void)
{
	(void)device_pin_write(pin_of(SIDE_LEFT, LED), 1);
	(void)device_pin_write(pin_of(SIDE_RIGHT, LED), 1);
}

static int
open_pins(struct eqml_ui *ui, enum side side)
{
	pins.led = pin_of(side, LED);
	pins.key = pin_of(side, KEY);
	pins.lit = pins.pressed = 0;
	pins.open = device_pin_write(pins.led, 1) == 0 &&
	    device_pin_write(pins.key, 1) == 0;
	pins.error = pins.open ? 0 : errno;
	(void)eqml_ui_set_int(ui, P(pinsOpen), pins.open);
	(void)eqml_ui_set_int(ui, P(ledPin), pins.led);
	(void)eqml_ui_set_int(ui, P(keyPin), pins.key);
	(void)eqml_ui_set_int(ui, P(pinLit), 0);
	(void)eqml_ui_set_int(ui, P(pinPressed), 0);
	(void)look_at_button(ui);
	return pins.open;
}

int
slot_open(struct eqml_ui *ui, enum side side, int port)
{
	if (port == PORT_PINS)
		return open_pins(ui, side);
	if (port != PORT_ADC)
		return 0;
	meter.pin = voltage_pin(side);
	meter.millivolts = -1;
	meter.open = 1;
	(void)eqml_ui_set_int(ui, P(meterPin), meter.pin);
	meter.open = look_at_voltage(ui);
	(void)eqml_ui_set_int(ui, P(meterOpen), meter.open);
	return meter.open;
}

void
slot_close(struct eqml_ui *ui)
{
	if (meter.open)
		(void)eqml_ui_set_int(ui, P(meterOpen), 0);
	meter.open = 0;
	if (!pins.open)
		return;
	pins.open = 0;
	(void)device_pin_write(pins.led, 1);
	(void)eqml_ui_set_int(ui, P(pinsOpen), 0);
}

void
slot_light(struct eqml_ui *ui)
{
	if (pins.open && device_pin_write(pins.led, pins.lit) == 0)
		pins.lit = !pins.lit;
	(void)eqml_ui_set_int(ui, P(pinLit), pins.lit);
}

int
slot_look(struct eqml_ui *ui)
{
	return meter.open ? look_at_voltage(ui) : look_at_button(ui);
}

int
slot_show_list(struct eqml_ui *ui, enum side side)
{
	int port, row = 0;

	for (; (port = slot_port(side, (size_t)row)) != PORT_NONE; row++) {
		const size_t at = (size_t)row * eqml_spark_step_slotPages_ports;
		const size_t text = (size_t)row *
		    eqml_spark_text_step_slotPages_ports;

		if (eqml_ui_set_bitmap(ui, N(slotPages_ports_item_picture) + at,
		    picture(N(listIcons_item), eqml_spark_step_listIcons,
		    port)) == -1 ||
		    eqml_ui_set(ui, T(slotPages_ports_item_name) + text,
		    port_name(port)) == -1 ||
		    eqml_ui_set(ui, T(slotPages_ports_item_note) + text,
		    translate("Slots", find_port(port)->use)) == -1)
			return -1;
	}
	return eqml_ui_set_int(ui, P(portCount), row);
}

/* The view of the side of the case in WirePlan.qml. */
#define ROWS (PINS / 2)
#define PLAN 36			/* the first row of contacts */
#define PITCH 29
#define CHIP 23
#define CHIP_WIDTH 66
#define SECOND 74		/* from the left column to the right one */
#define EDGE 208		/* the right side of the case */
#define HEIGHT 304
#define TOP 26			/* of the case */
#define BOX 300			/* the other device */
#define WIRES_MAX 5
#define WIRE 3

/* The number of a contact in the view, row by row. The odd contacts are near the
 * screen. The connector at the left stands on its head, thus its power is at the
 * bottom. */
static int
chip_of(enum side side, int pin)
{
	const int row = (pin - 1) / 2, near = pin % 2;
	const int first = side == SIDE_RIGHT ? near : !near;

	return 2 * (side == SIDE_RIGHT ? ROWS - 1 - row : row) + !first;
}

static int
move_to(struct eqml_ui *ui, size_t node, int x, int y)
{
	return eqml_ui_set_coordinate(ui, node, EQML_AXIS_X, x, 0) == -1 ||
	    eqml_ui_set_coordinate(ui, node, EQML_AXIS_Y, y, 0) == -1 ? -1 : 0;
}

static int
line_at(struct eqml_ui *ui, size_t node, int x, int y, int width, int height,
    uint16_t color)
{
	return move_to(ui, node, x, y) == -1 ||
	    eqml_ui_set_size(ui, node, (uint16_t)width, (uint16_t)height) == -1 ||
	    eqml_ui_set_color(ui, node, color) == -1 ? -1 : 0;
}

static int
show_contact(struct eqml_ui *ui, enum side side, int pin, uint16_t color,
    uint16_t ink)
{
	const size_t chip = (size_t)chip_of(side, pin);
	const size_t at = chip * eqml_spark_step_slotPages_wires_contact;

	return eqml_ui_set_color(ui, N(slotPages_wires_contact_chip) + at,
	    color) == -1 ||
	    eqml_ui_set_color(ui, N(slotPages_wires_contact_name) + at,
	    ink) == -1 ||
	    eqml_ui_set(ui, T(slotPages_wires_contact_name) + chip *
	    eqml_spark_text_step_slotPages_wires_contact,
	    labels[side][pin - 1]) == -1 ? -1 : 0;
}

/* Lead a wire from its contact at the row "from" to a row at the device. */
static int
show_wire(struct eqml_ui *ui, enum side side, const struct wire *w, int i,
    int count, int from, int to)
{
	const size_t at = (size_t)i * eqml_spark_step_slotPages_wires_wire;
	const int up = to < from;
	const int lane = EDGE + 12 + 16 * (up ? i : count - 1 - i);
	const int right = chip_of(side, w->pin) % 2;
	const int start = (side == SIDE_RIGHT ? 58 : 42) +
	    (right ? SECOND + CHIP_WIDTH : CHIP_WIDTH / 2);

	return show_contact(ui, side, w->pin, w->color, INK) == -1 ||
	    line_at(ui, N(slotPages_wires_wire_first) + at, start, from,
	    lane - start + WIRE, WIRE, w->color) == -1 ||
	    line_at(ui, N(slotPages_wires_wire_lane) + at, lane, up ? to : from,
	    WIRE, abs(from - to) + WIRE, w->color) == -1 ||
	    line_at(ui, N(slotPages_wires_wire_last) + at, lane, to,
	    BOX - lane + 2, WIRE, w->color) == -1 ||
	    line_at(ui, N(slotPages_wires_wire_end) + at, BOX - 4, to - 5, 13, 13,
	    w->color) == -1 ||
	    move_to(ui, N(slotPages_wires_wire_label) + at, BOX + 18,
	    to - 8) == -1 ||
	    eqml_ui_set(ui, T(slotPages_wires_wire_label) + (size_t)i *
	    eqml_spark_text_step_slotPages_wires_wire,
	    translate("Slots", w->end)) == -1 ? -1 : 0;
}

static int
show_wires(struct eqml_ui *ui, enum side side, const struct port *port)
{
	const struct wire *wires = port->wires[side];
	int order[WIRES_MAX], from[WIRES_MAX], count = 0, size, box;
	const int step = 42;

	for (int pin = 1; pin <= PINS; pin++)
		if (show_contact(ui, side, pin, BG, MUTED) == -1)
			return -1;
	while (count < WIRES_MAX && wires[count].pin != 0)
		count++;
	/* Wires in the order of their contacts do not cross. */
	for (int i = 0; i < count; i++) {
		const int chip = chip_of(side, wires[i].pin);
		/* From the left column a wire goes below the right one. */
		const int row = PLAN + chip / 2 * PITCH +
		    (chip % 2 == 0 ? CHIP + 1 : CHIP / 2 - 1);
		int at = i;

		for (; at > 0 && from[at - 1] > row; at--) {
			from[at] = from[at - 1];
			order[at] = order[at - 1];
		}
		from[at] = row;
		order[at] = i;
	}
	size = count * step + 40;
	box = TOP + (HEIGHT - size) / 2;
	if (move_to(ui, N(slotPages_wires_other), BOX, box) == -1 ||
	    eqml_ui_set_size(ui, N(slotPages_wires_other), 152,
	    (uint16_t)size) == -1)
		return -1;
	for (int i = 0; i < WIRES_MAX; i++) {
		if (eqml_ui_set_visible(ui, N(slotPages_wires_wire_all) +
		    (size_t)i * eqml_spark_step_slotPages_wires_wire,
		    i < count) == -1)
			return -1;
		if (i < count && show_wire(ui, side, &wires[order[i]], i, count,
		    from[i], box + 40 + i * step + 12) == -1)
			return -1;
	}
	return eqml_ui_set(ui, T(portDevice), translate("Slots", port->device));
}

int
slot_show_port(struct eqml_ui *ui, enum side side, int number)
{
	const struct port *port = find_port(number);
	const int closed = (number == PORT_PINS && !pins.open) ||
	    (number == PORT_ADC && !meter.open);

	if (port->drawing == WIRES && show_wires(ui, side, port) == -1)
		return -1;
	return eqml_ui_set_int(ui, P(plan), (int)port->drawing) == -1 ||
	    eqml_ui_set_int(ui, P(portWorks), port->works &&
	    !closed) == -1 ||
	    eqml_ui_set(ui, T(portName), translate("Slots", port->name)) == -1 ||
	    eqml_ui_set(ui, T(portNotes),
	    translate("Slots", port->notes)) == -1 ||
	    eqml_ui_set(ui, T(portState),
	    closed && number == PORT_ADC ?
	    translate("Slots", "no driver yet") :
	    closed && pins.error == EBUSY ?
	    translate("Slots", "another driver has these pins") :
	    closed && pins.error == EPERM ?
	    translate("Slots", "not in /etc/gpio.conf") :
	    closed ? translate("Slots", "there is no /dev/gpio0") :
	    translate("Slots", port->state)) == -1 ? -1 : 0;
}
