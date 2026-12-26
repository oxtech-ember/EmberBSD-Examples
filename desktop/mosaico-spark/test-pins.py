#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Use the LED and the button of slots.c with a model of the pins."""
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
struct eqml_ui;
enum side { SIDE_LEFT, SIDE_RIGHT };
enum { LEDPIN, KEYPIN, OPEN, LIT, PRESSED, COUNT };
#define P(name) P_##name
enum { P_ledPin, P_keyPin, P_pinsOpen, P_pinLit, P_pinPressed };
static int values[COUNT], levels[64], fault;
static int eqml_ui_set_int(struct eqml_ui *ui, size_t p, int v) { (void)ui; values[p] = v; return 0; }
static int slot_look(struct eqml_ui *);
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
    assert(slot_open_pins(NULL, SIDE_RIGHT) == 1 && values[P_pinsOpen] && !values[P_pinLit]);
    assert(values[P_ledPin] == 38 && values[P_keyPin] == 5 && levels[38] == 1 && levels[5] == 1);
    slot_light(NULL);
    assert(levels[38] == 0 && values[P_pinLit]);
    slot_light(NULL);
    assert(levels[38] == 1 && !values[P_pinLit]);
    assert(slot_look(NULL) == 0);
    levels[5] = 0;
    assert(slot_look(NULL) == 1 && values[P_pinPressed] && slot_look(NULL) == 0);
    slot_light(NULL);
    slot_close_pins(NULL);
    assert(levels[38] == 1 && !values[P_pinsOpen]);
    slot_light(NULL);
    assert(levels[38] == 1);
    assert(slot_open_pins(NULL, SIDE_LEFT) == 0 && pins.error == EBUSY && slot_look(NULL) == 0);
    fault = EPERM;
    assert(slot_open_pins(NULL, SIDE_RIGHT) == 0 && pins.error == EPERM && !values[P_pinsOpen]);
    slot_reset_pins();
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
    code = source[source.index('static struct {\n\tint open'):source.index('int\nslot_show_list')]
    with tempfile.TemporaryDirectory() as work:
        file, program = Path(work) / 'pins.c', Path(work) / 'pins'
        file.write_text(DRIVER + labels + code + MAIN)
        subprocess.run([args.cc, '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        str(file), '-o', str(program)], check=True)
        subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
