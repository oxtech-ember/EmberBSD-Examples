#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Give status_power() of status.c the values of a gauge and compare the events."""
import argparse
import os
from pathlib import Path
import re
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
DRIVER = r'''
#include <assert.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
struct eqml_ui;
struct power { int percent, milliamps, centivolts; };
enum rest { REST_USB, REST_CLOCK, REST_DARK };
enum { P_battery, P_charging };
#define P(name) P_##name
static struct { int rest; } settings;
static struct { int seen, plugged, empty; struct power power; uint64_t power_at; } s;
static struct power gauge;
static int broken, shown[2] = { -1, 0 };
static uint64_t now;
static int device_power(struct power *power) {
    *power = gauge;
    if (broken)
        power->milliamps = 0;
    return broken ? -1 : 0;
}
static int eqml_ui_set_int(struct eqml_ui *ui, size_t p, int v) { (void)ui; shown[p] = v; return 0; }
'''
MAIN = r'''
static enum power_event look(int percent, int milliamps) {
    gauge = (struct power){ percent, milliamps, 390 };
    assert(status_power_wait(now) == 0);
    const enum power_event event = status_power(NULL, 1, now);
    assert(status_power(NULL, 1, now) == POWER_SAME && status_power_wait(now) == POWER_MS);
    now += POWER_MS;
    return event;
}
int main(void) {
    struct power power;
    /* Without a gauge there is no event and no battery, and the clock shows. */
    broken = 1;
    assert(look(60, -90) == POWER_SAME && shown[0] == -1 && status_may_rest());
    broken = 0;
    assert(look(60, -90) == POWER_SAME && shown[0] == 60 && !shown[1] && !status_may_rest());
    /* One error is not a charger. */
    broken = 1;
    assert(look(60, -90) == POWER_SAME && !shown[1]);
    broken = 0;
    assert(look(60, -90) == POWER_SAME);
    assert(look(60, 200) == POWER_PLUGGED && shown[1] && status_may_rest());
    /* A full battery has no current. */
    assert(look(100, 0) == POWER_SAME && status_battery(&power) && power.percent == 100);
    assert(look(100, -80) == POWER_UNPLUGGED && !shown[1] && !status_battery(&power));
    /* One warning, also if the last percent comes and goes. */
    assert(look(11, -80) == POWER_SAME && look(10, -80) == POWER_LOW);
    assert(look(11, -80) == POWER_SAME && look(10, -80) == POWER_SAME);
    assert(look(10, 200) == POWER_PLUGGED && look(10, -80) == POWER_UNPLUGGED);
    s = (__typeof__(s)){ 0 };
    now += 1;
    assert(look(8, -80) == POWER_LOW && look(8, -80) == POWER_SAME);
    puts("power: PASS");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    args = parser.parse_args()
    source = (HERE / 'status.c').read_text()
    header = (HERE / 'status.h').read_text()
    defines = ''.join(re.findall(r'^#define (?:\w*POWER_MS|\w+_PERCENT|ON_BATTERY) .*\n', source, re.M))
    events = re.search(r'^enum power_event \{.*?\};\n', header, re.M | re.S)[0]
    names = 'status_power', 'status_power_wait', 'status_battery', 'status_may_rest'
    functions = ''.join('static ' + re.search(r'^[\w ]+\n' + name + r'\(.*?\n}\n', source, re.S | re.M)[0]
                        for name in names)
    with tempfile.TemporaryDirectory() as work:
        file, program = Path(work) / 'power.c', Path(work) / 'power'
        file.write_text(defines + DRIVER + events + functions + MAIN)
        subprocess.run([args.cc, '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        str(file), '-o', str(program)], check=True)
        subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
