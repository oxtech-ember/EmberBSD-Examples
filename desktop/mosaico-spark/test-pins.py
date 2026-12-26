#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Use the LED, the button and the voltage of slots.c with a model of the pins."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
DRIVER = r'''
#include <assert.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
struct eqml_ui;
enum side { SIDE_LEFT, SIDE_RIGHT };
enum { COUNT = 8, PORT_PINS = 6, PORT_ADC, DEVICE_VOLTAGE_MAX = 2000 };
#define P(name) P_##name
enum { P_ledPin, P_keyPin, P_pinsOpen, P_pinLit, P_pinPressed, P_meterOpen, P_meterPin, P_meterMillivolts };
#define T(name) 0
static char text[32];
static int voltage = -1;
static int device_voltage(int pin) { return pin == 46 ? voltage : -1; }
static const char *translate(const char *context, const char *t) { (void)context; return t; }
static int eqml_ui_set(struct eqml_ui *ui, size_t t, const char *v) { (void)ui; (void)t; (void)snprintf(text, sizeof(text), "%s", v); return 0; }
static int values[COUNT], levels[64], fault;
static int eqml_ui_set_int(struct eqml_ui *ui, size_t p, int v) { (void)ui; values[p] = v; return 0; }
static int device_pin_read(int pin) { return levels[pin]; }
static int device_pin_write(int pin, int level) {
    if (fault != 0 || pin == 15 || pin == 4) { errno = fault != 0 ? fault : EBUSY; return -1; }
    levels[pin] = level; return 0;
}
'''
MAIN = r'''
int main(void) {
    /* The program before this one ended with the LED on. */
    levels[38] = 0;
    slot_reset_pins();
    assert(levels[38] == 1);
    assert(slot_open(NULL, SIDE_RIGHT, PORT_PINS) == 1 && values[P_pinsOpen] && !values[P_pinLit]);
    assert(values[P_ledPin] == 38 && values[P_keyPin] == 5 && levels[38] == 1 && levels[5] == 1);
    slot_light(NULL);
    assert(levels[38] == 0 && values[P_pinLit]);
    slot_light(NULL);
    assert(levels[38] == 1 && !values[P_pinLit]);
    assert(slot_look(NULL) == 0);
    levels[5] = 0;
    assert(slot_look(NULL) == 1 && values[P_pinPressed] && slot_look(NULL) == 0);
    slot_light(NULL);
    slot_close(NULL);
    assert(levels[38] == 1 && !values[P_pinsOpen]);
    slot_light(NULL);
    assert(levels[38] == 1);
    assert(slot_open(NULL, SIDE_LEFT, PORT_PINS) == 0 && pins.error == EBUSY && slot_look(NULL) == 0);
    fault = EPERM;
    assert(slot_open(NULL, SIDE_RIGHT, PORT_PINS) == 0 && pins.error == EPERM && !values[P_pinsOpen]);
    slot_reset_pins();
    /* No driver, and then the turn of a potentiometer. */
    assert(slot_open(NULL, SIDE_RIGHT, PORT_ADC) == 0 && !values[P_meterOpen]);
    voltage = 1384;
    assert(slot_open(NULL, SIDE_LEFT, PORT_ADC) == 0 && !values[P_meterOpen]);
    assert(slot_open(NULL, SIDE_RIGHT, PORT_ADC) == 1 && values[P_meterOpen] && values[P_meterPin] == 46);
    assert(values[P_meterMillivolts] == 1384 && strcmp(text, "1.38 V") == 0);
    voltage = 1390;
    assert(slot_look(NULL) == 0);
    voltage = 996;
    assert(slot_look(NULL) == 1 && strcmp(text, "1.00 V") == 0);
    voltage = -1;
    assert(slot_look(NULL) == 1 && strcmp(text, "no answer") == 0 && slot_look(NULL) == 0);
    voltage = 0;
    assert(slot_look(NULL) == 1 && strcmp(text, "0.00 V") == 0);
    voltage = 2000;
    assert(slot_look(NULL) == 1 && strcmp(text, "2 V or more") == 0);
    slot_close(NULL);
    assert(!values[P_meterOpen]);
    assert(slot_open(NULL, SIDE_RIGHT, 5) == 0);
    puts("pins: PASS");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    args = parser.parse_args()
    source = (HERE / 'slots.c').read_text()
    labels = re.search(r'#define PINS .*?\n#define LED .*?\n#define KEY .*?\n', source, re.S)[0]
    labels += re.search(r'static const char \*const labels.*?\n};\n', source, re.S)[0]
    labels += re.search(r'static int\npin_of\(.*?\n}\n', source, re.S)[0]
    labels += re.search(r'static int\nvoltage_pin\(.*?\n}\n', source, re.S)[0]
    code = source[source.index('static struct {\n\tint open'):source.index('int\nslot_show_list')]
    with tempfile.TemporaryDirectory() as work:
        file, program = Path(work) / 'pins.c', Path(work) / 'pins'
        file.write_text(DRIVER + labels + code + MAIN)
        subprocess.run([args.cc, '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        str(file), '-o', str(program)], check=True)
        subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
