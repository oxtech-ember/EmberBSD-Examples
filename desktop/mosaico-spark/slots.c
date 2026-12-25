/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include <sys/types.h>
#include <sys/ioctl.h>

#include <dev/i2c/i2c_io.h>

#include <fcntl.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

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
	{ "Камера", "КАМ", "Готовый модуль, только слева", "работает", 1, ICON_CAMERA,
	    1U << SIDE_LEFT, CAMERA_PLAN, NULL, { { { 0 } } },
	    "Оранжевый объектив смотрит на тебя,\n"
	    "вспышки — от тебя.\n"
	    "Камера занимает весь левый разъём." },
	{ "Модуль взаимодействия", "МОД", "Свет, движение, ИК, кнопки",
	    "узнаю, управлять пока не умею", 0, ICON_CHIP, BOTH, MODULE_PLAN, NULL,
	    { { { 0 } } },
	    "Подходит к любой стороне. Датчик света\n"
	    "(жёлтый) справа сверху, а слева снизу:\n"
	    "модуль повёрнут на 180°." },
	{ "I²C", "I²C", "Датчики и маленькие экраны", "шина включена, /dev/iic",
	    1, ICON_CHIP, BOTH, WIRES, "Датчик 3,3 В",
	    { { { 19, ORANGE, "VCC" }, { 20, MUTED, "GND" },
	    { 16, MINT, "SDA" }, { 14, SKY, "SCL" } },
	    { { 19, ORANGE, "VCC" }, { 20, MUTED, "GND" },
	    { 16, MINT, "SDA" }, { 14, SKY, "SCL" } } },
	    "Шина одна на обе стороны. Адреса 50 и 51\n"
	    "заняты памятью модулей." },
	{ "UART", "UART", "Консоль и другие платы",
	    "занят журналом системы, 115200", 1, ICON_PLUG, 1U << SIDE_RIGHT, WIRES,
	    "Адаптер 3,3 В",
	    { { { 0 } }, { { 15, MINT, "RX" }, { 13, SKY, "TX" },
	    { 20, MUTED, "GND" } } },
	    "Крест-накрест: TX сюда, RX туда.\n"
	    "Питание адаптера не соединяй. На корпусе\n"
	    "подписано UART: TX ближе к IN." },
	{ "USB для отладки", "USB", "Serial/JTAG процессора", "система его не включает",
	    0, ICON_PLUG, 1U << SIDE_LEFT, WIRES, "Кабель USB",
	    { { { 13, SKY, "D−" }, { 15, MINT, "D+" }, { 20, MUTED, "GND" } },
	    { { 0 } } },
	    "Красный провод кабеля (+5 В) не нужен.\n"
	    "С модулем камеры не работает: ей нужны\n"
	    "эти же контакты." },
	{ "Цифровые контакты", "GPIO", "Кнопки, светодиоды, реле", "драйвера пока нет",
	    0, ICON_BUTTON, BOTH, WIRES, "Светодиод",
	    { { { 11, MINT, "330 Ом, +" }, { 20, MUTED, "−" } },
	    { { 11, MINT, "330 Ом, +" }, { 20, MUTED, "−" } } },
	    "Подойдут контакты с номерами, кроме 0, 1\n"
	    "и 39. Реле и моторы — через ключ." },
	{ "Аналоговый вход", "ADC", "Измерить напряжение", "драйвера пока нет",
	    0, ICON_MIND, BOTH, WIRES, "Потенциометр",
	    { { { 19, ORANGE, "верх" }, { 1, MINT, "движок" },
	    { 20, MUTED, "низ" } },
	    { { 19, ORANGE, "верх" }, { 2, MINT, "движок" },
	    { 20, MUTED, "низ" } } },
	    "Не выше 3,3 В. Контакты CODEC справа\n"
	    "заняты звуком." },
	{ "Аналоговый выход", "DAC", "Напряжение от 0 до 3,3 В", "драйвера пока нет",
	    0, ICON_SPEAKER, BOTH, WIRES, "Вход усилителя",
	    { { { 12, MINT, "сигнал" }, { 20, MUTED, "GND" } },
	    { { 12, MINT, "сигнал" }, { 20, MUTED, "GND" } } },
	    "Динамик напрямую не подключай:\nнужен усилитель." },
	{ "Касание", "TCH", "Площадка вместо кнопки", "драйвера пока нет", 0, ICON_BUTTON,
	    BOTH, WIRES, "Площадка",
	    { { { 6, MINT, "фольга" } }, { { 6, MINT, "фольга" } } },
	    "Хватит одного провода, чем короче,\nтем лучше." },
	{ "Питание", "5 В", "Вход 5 В, выходы 5 и 3,3 В", "работает", 1, ICON_BATTERY,
	    BOTH, WIRES, "Блок 5 В",
	    { { { 17, ORANGE, "+5 В" }, { 20, MUTED, "−" } },
	    { { 17, ORANGE, "+5 В" }, { 20, MUTED, "−" } } },
	    "IN — единственный вход, ровно 5 В.\n"
	    "3V и 5V — это выходы для модулей:\n"
	    "внешнее питание на них не подавай." },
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
	return find_port(port)->name;
}

const char *
port_use(int port)
{
	return find_port(port)->use;
}

const char *
port_tag(int port)
{
	return find_port(port)->tag;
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
	    "экран", MUTED);
	centered(SMALL, side == SIDE_RIGHT ? LEFT + PLATE - 26 : LEFT + 26, y,
	    "спина", MUTED);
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
		centered(SMALL, (BOX + LEFT + WIDE) / 2, box + 8, port->device,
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
			panel_text(SMALL, BOX + 18, to - 9, 130, w->end, CREAM);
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
	panel_text(BOLD, 88, y + 14, 350, camera ? "На ходу не вынимай" :
	    "Сначала выключи плату", ORANGE);
	(void)lines(48, y + 46, camera ?
	    "Вставить на ходу можно, вынуть — нельзя.\n"
	    "Надёжнее выключить плату: коротко нажми\n"
	    "кнопку справа от USB." :
	    "Коротко нажми кнопку справа от USB.\n"
	    "Вынуть кабель мало: внутри батарея.\n"
	    "На сигналах 3,3 В, 5 В может их сжечь.", CREAM);
	return y + height + 14;
}

int
slot_draw_port(enum side side, int number, int y)
{
	const struct port *port = find_port(number);

	y = warning(y, port->drawing == CAMERA_PLAN);
	if (port->drawing == WIRES) {
		y = lines(LEFT, y, side == SIDE_RIGHT ?
		    "Поверни плату правым боком к себе,\n"
		    "оранжевая кнопка сверху:" :
		    "Поверни плату левым боком к себе,\n"
		    "оранжевая кнопка сверху:", MUTED) + 10;
		y = draw_wires(side, port, y);
	} else {
		y = lines(LEFT, y, side == SIDE_RIGHT ?
		    "Экраном к себе, модуль справа:" :
		    "Экраном к себе, модуль слева:", MUTED);
		y = draw_module(side, port->drawing, y);
	}
	y = lines(LEFT, y, port->notes, CREAM) + 8;
	{
		const int x = panel_text(SMALL, LEFT, y, 100, "Сейчас: ", MUTED);

		panel_text(SMALL, x, y, LEFT + WIDE - x, port->state,
		    port->works ? MINT : SAND);
	}
	return y + LINE + 8;
}

int
slot_draw_button(int y)
{
	draw_case(240 - CASE / 2, y + 16, 1);
	centered(SMALL, 240, y + 16 + CASE / 2 - 11, "Нажми", CREAM);
	return y + CASE + 36;
}
