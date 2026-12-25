/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <dev/i2c/i2c_io.h>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#include "translate.h"
#include "slots.h"

#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#define LEFT 28
#define WIDE 424
#define LINE 26
#define PINS 20
#define SKY RGB(0x8c, 0xc4, 0xff)
#define SAND RGB(0xff, 0xd2, 0x7a)
#define BLACK RGB(0x08, 0x0b, 0x0c)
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
	    QT_TRANSLATE_NOOP("Slots", "no driver yet"),
	    0, ICON_BUTTON, BOTH, WIRES, QT_TRANSLATE_NOOP("Slots", "LED"),
	    { { { 11, MINT, QT_TRANSLATE_NOOP("Slots", "330 Ω, +") },
	    { 20, MUTED, "−" } },
	    { { 11, MINT, QT_TRANSLATE_NOOP("Slots", "330 Ω, +") },
	    { 20, MUTED, "−" } } },
	    QT_TRANSLATE_NOOP("Slots",
	    "Use the pins with numbers, but not 0, 1\n"
	    "and 39. Relays and motors need a driver.") },
	{ QT_TRANSLATE_NOOP("Slots", "Analog input"), "ADC",
	    QT_TRANSLATE_NOOP("Slots", "Measure a voltage"),
	    QT_TRANSLATE_NOOP("Slots", "no driver yet"),
	    0, ICON_MIND, BOTH, WIRES,
	    QT_TRANSLATE_NOOP("Slots", "Potentiometer"),
	    { { { 19, ORANGE, QT_TRANSLATE_NOOP("Slots", "top") },
	    { 1, MINT, QT_TRANSLATE_NOOP("Slots", "wiper") },
	    { 20, MUTED, QT_TRANSLATE_NOOP("Slots", "bottom") } },
	    { { 19, ORANGE, QT_TRANSLATE_NOOP("Slots", "top") },
	    { 2, MINT, QT_TRANSLATE_NOOP("Slots", "wiper") },
	    { 20, MUTED, QT_TRANSLATE_NOOP("Slots", "bottom") } } },
	    QT_TRANSLATE_NOOP("Slots",
	    "At most 3.3 V. The sound uses the CODEC\n"
	    "pins at the right side.") },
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
port_use(int port)
{
	return translate("Slots", find_port(port)->use);
}

const char *
port_tag(int port)
{
	return translate("Slots", find_port(port)->tag);
}

enum icon
port_icon(int port)
{
	return find_port(port)->icon;
}

int
port_live(int port, enum module module)
{
	return port == PORT_CAMERA ? module == MODULE_CAMERA :
	    port == PORT_MODULE ? module == MODULE_OTHER :
	    find_port(port)->works;
}

static int
lines(int x, int y, const char *text, uint16_t color)
{
	char line[160];

	while (*text != '\0') {
		const size_t length = strcspn(text, "\n");

		(void)snprintf(line, sizeof(line), "%.*s", (int)length, text);
		panel_text(SMALL, x, y, 480 - x, line, color);
		y += LINE;
		text += length + (text[length] == '\n');
	}
	return y;
}

static void
centered(enum font font, int x, int y, const char *text, uint16_t color)
{
	const int width = panel_text_width(font, text);

	panel_text(font, x - width / 2, y, width, text, color);
}

/* The view of the side of the case. Three pixels are one wire. */
#define ROWS (PINS / 2)
#define PITCH 29
#define CHIP 23
#define CHIP_WIDTH 66
#define PLATE 180
#define SECOND (LEFT + CHIP_WIDTH)	/* a chip after this is in the right column */
#define SCREEN 16		/* the edge of the screen */
#define BOX 300

/* A chip of a contact: its column and row in this view. The odd contacts are
 * near the screen. The connector at the left stands on its head, thus its power
 * is at the bottom. */
static void
place(enum side side, int pin, int top, int *x, int *y)
{
	const int row = (pin - 1) / 2, near = pin % 2;
	const int first = side == SIDE_RIGHT ? near : !near;

	*x = LEFT + 14 + (side == SIDE_RIGHT ? SCREEN : 0) +
	    (first ? 0 : CHIP_WIDTH + 8);
	*y = top + 10 + PITCH * (side == SIDE_RIGHT ? ROWS - 1 - row : row);
}

static int
draw_wires(enum side side, const struct port *port, int y)
{
	const struct wire *wires = port->wires[side];
	const int top = y + LINE, height = ROWS * PITCH + 14;
	int order[5], from[5], count = 0;
	const int screen = side == SIDE_RIGHT ? LEFT : LEFT + PLATE - SCREEN;

	centered(SMALL, side == SIDE_RIGHT ? LEFT + 30 : LEFT + PLATE - 30, y,
	    translate("Slots", "screen"), MUTED);
	centered(SMALL, side == SIDE_RIGHT ? LEFT + PLATE - 26 : LEFT + 26, y,
	    translate("Slots", "back"), MUTED);
	panel_round(LEFT, top, PLATE, height, 12, CARD);
	panel_round(screen, top + 12, SCREEN - 4, height - 24, 5, BLACK);
	for (int pin = 1; pin <= PINS; pin++) {
		int x, row;

		place(side, pin, top, &x, &row);
		panel_round(x, row, CHIP_WIDTH, CHIP, 7, BG);
		centered(SMALL, x + CHIP_WIDTH / 2, row + 1, labels[side][pin - 1],
		    MUTED);
	}
	while (count < 5 && wires[count].pin != 0)
		count++;
	/* Wires in the order of their contacts do not cross. */
	for (int i = 0; i < count; i++) {
		int x, row, at = i;

		place(side, wires[i].pin, top, &x, &row);
		/* From the left column a wire goes below the right one. */
		row += x < SECOND ? CHIP + 1 : CHIP / 2 - 1;
		for (; at > 0 && from[at - 1] > row; at--) {
			from[at] = from[at - 1];
			order[at] = order[at - 1];
		}
		from[at] = row;
		order[at] = i;
	}
	{
		const int step = 42, size = count * step + 40;
		const int box = top + (height - size) / 2;

		panel_round(BOX, box, LEFT + WIDE - BOX, size, 14, CARD);
		centered(SMALL, (BOX + LEFT + WIDE) / 2, box + 8, translate("Slots", port->device),
		    CREAM);
		for (int i = 0; i < count; i++) {
			const struct wire *w = &wires[order[i]];
			const int to = box + 40 + i * step + 12;
			const int up = to < from[i];
			const int lane = LEFT + PLATE + 12 +
			    16 * (up ? i : count - 1 - i);
			int x, row, start;

			place(side, w->pin, top, &x, &row);
			start = x < SECOND ? x + CHIP_WIDTH / 2 :
			    x + CHIP_WIDTH;
			panel_round(x, row, CHIP_WIDTH, CHIP, 7, w->color);
			centered(SMALL, x + CHIP_WIDTH / 2, row + 1,
			    labels[side][w->pin - 1], INK);
			panel_fill(start, from[i], lane - start + 3, 3,
			    w->color);
			panel_fill(lane, up ? to : from[i], 3,
			    (up ? from[i] - to : to - from[i]) + 3, w->color);
			panel_fill(lane, to, BOX - lane + 2, 3, w->color);
			panel_round(BOX - 4, to - 5, 13, 13, 6, w->color);
			panel_text(SMALL, BOX + 18, to - 9, 130, translate("Slots",
			    w->end), CREAM);
		}
	}
	return top + height + 12;
}

#define CASE 170

/* The case from the front: the screen, the USB port and the orange button. */
static void
draw_case(int x, int y, int strong)
{
	panel_round(x + CASE - 62, y - 7, 40, 14, 5, strong ? ORANGE :
	    RGB(0xb8, 0x60, 0x3a));
	panel_round(x, y, CASE, CASE, 24, CREAM);
	panel_round(x + 9, y + 9, CASE - 18, CASE - 18, 18, BLACK);
	panel_round(x + CASE / 2 - 17, y + CASE - 6, 34, 9, 4, MUTED);
}

/* An arrow between a module and the case. */
static void
arrow(int x, int y, int right)
{
	panel_fill(x, y - 1, 26, 3, ORANGE);
	for (int i = 0; i < 9; i++)
		panel_fill(right ? x + 26 - i + 8 - 9 : x + i, y - i, 1, 2 * i + 1,
		    ORANGE);
}

static int
draw_module(enum side side, enum drawing drawing, int y)
{
	const int camera = drawing == CAMERA_PLAN, width = camera ? 74 : 122;
	const int all = CASE + 42 + width, start = 240 - all / 2;
	const int body = side == SIDE_LEFT ? start + width + 42 : start;
	const int module = side == SIDE_LEFT ? start : start + CASE + 42;

	y += 12;
	draw_case(body, y, 0);
	panel_round(module, y + 8, width, CASE - 16, 12, camera ? CREAM : CARD);
	if (camera) {
		panel_round(module + 10, y + 48, 54, 54, 27, ORANGE);
		panel_round(module + 23, y + 61, 28, 28, 14, BLACK);
	} else {
		const int inner = side == SIDE_LEFT ? module + width - 18 :
		    module + 6;
		const int outer = side == SIDE_LEFT ? module + 6 :
		    module + width - 50;

		for (int i = 0; i < 4; i++)
			panel_round(inner, y + 26 + i * 35, 12, 12, 3, MINT);
		panel_round(outer, y + 63, 44, 44, 22, CREAM);
		/* The light sensor shows the direction. */
		panel_round(outer + 14, side == SIDE_LEFT ? y + 128 : y + 24, 18,
		    18, 9, SAND);
	}
	arrow(side == SIDE_LEFT ? module + width + 8 : body + CASE + 8,
	    y + CASE / 2, side == SIDE_LEFT);
	return y + CASE + 22;
}

static int
warning(int y, int camera)
{
	const int height = 134;

	panel_round(LEFT, y, WIDE, height, 18, CARD);
	panel_round(LEFT, y + 14, 4, height - 28, 2, ORANGE);
	panel_icon(ICON_WARNING, 46, y + 14, ORANGE);
	panel_text(BOLD, 88, y + 14, 350, camera ?
	    translate("Slots", "Do not unplug a live camera") :
	    translate("Slots", "Turn the board off first"), ORANGE);
	(void)lines(48, y + 46, camera ?
	    translate("Slots", "You can plug it in live, but not unplug it.\n"
	    "It is safer to turn the board off: a short\n"
	    "press on the button right of the USB port.") :
	    translate("Slots", "Short press on the button right of USB.\n"
	    "Without USB the battery still powers it.\n"
	    "Signals are 3.3 V, and 5 V can burn them."), CREAM);
	return y + height + 14;
}

int
slot_draw_port(enum side side, int number, int y)
{
	const struct port *port = find_port(number);

	y = warning(y, port->drawing == CAMERA_PLAN);
	if (port->drawing == WIRES) {
		y = lines(LEFT, y, side == SIDE_RIGHT ?
		    translate("Slots",
		    "Turn the right side of the board to you,\n"
		    "with the orange button on top:") :
		    translate("Slots",
		    "Turn the left side of the board to you,\n"
		    "with the orange button on top:"), MUTED) + 10;
		y = draw_wires(side, port, y);
	} else {
		y = lines(LEFT, y, side == SIDE_RIGHT ?
		    translate("Slots",
		    "The screen to you, the module at the right:") :
		    translate("Slots",
		    "The screen to you, the module at the left:"), MUTED);
		y = draw_module(side, port->drawing, y);
	}
	y = lines(LEFT, y, translate("Slots", port->notes), CREAM) + 8;
	{
		const int x = panel_text(SMALL, LEFT, y, 100,
		    translate("Slots", "Now: "), MUTED);

		panel_text(SMALL, x, y, LEFT + WIDE - x, translate("Slots", port->state),
		    port->works ? MINT : SAND);
	}
	return y + LINE + 8;
}

int
slot_draw_button(int y)
{
	draw_case(240 - CASE / 2, y + 16, 1);
	centered(SMALL, 240, y + 16 + CASE / 2 - 11,
	    translate("Slots", "Press"), CREAM);
	return y + CASE + 36;
}
