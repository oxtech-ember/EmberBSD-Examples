#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Give motions of a hand to motion.c."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
TEST = r'''
#include <assert.h>
#include <stdio.h>
#include "motion.h"
static uint64_t now = 1000;
static struct look look;
static unsigned int seen, shakes;
/* Return the last gesture, and count all of them in seen. */
static enum motion hold(int x, int y, int z, int ms) {
    enum motion last = MOTION_NONE;
    for (const uint64_t end = now + (uint64_t)ms; now < end; now += MOTION_MS) {
        const int noise = (int)(now / 100 % 3) * 40;
        const enum motion m = motion_step((const int[3]){ x + noise, y, z - noise }, now, &look);
        if (m != MOTION_NONE) { last = m; seen++; shakes += m == MOTION_SHAKEN; }
    }
    return last;
}
static enum motion shake(int times) {
    enum motion last = MOTION_NONE;
    for (int i = 0; i < times; i++) {
        const enum motion m = hold(i % 2 ? 9000 : -9000, 2000, 9000, 200);
        if (m != MOTION_NONE) last = m;
    }
    return last;
}
int main(int argc, char **argv) {
    (void)argv;
    /* A start on its face is a gesture, too, but not from the first sample. */
    if (argc > 1) {
        assert(hold(0, 0, -9800, 800) == MOTION_NONE && hold(0, 0, -9800, 200) == MOTION_FACE_DOWN);
        return 0;
    }
    /* On a table, and leaning: neither gestures nor a look aside. */
    assert(hold(3100, 500, 9250, 10000) == MOTION_NONE && look.x == 0 && look.y == 0);
    /* A knock is one sample. */
    assert(hold(3100, 500, 14000, 100) == MOTION_NONE && hold(3100, 500, 9250, 5000) == MOTION_NONE);
    /* In the hand: once, also if the hand moves on. */
    assert(hold(6000, 500, 7600, 200) == MOTION_PICKED);
    assert(hold(8000, 1500, 5000, 1000) == MOTION_NONE && hold(5000, 0, 8400, 1000) == MOTION_NONE);
    /* The left side goes up: the eyes slide to the right, then come back. */
    assert(hold(5000, 5000, 7000, 200) == MOTION_NONE && look.x == 14);
    assert(hold(5000, -5000, 7000, 200) == MOTION_NONE && look.x == -14);
    assert(hold(9000, 0, 3000, 200) == MOTION_NONE && look.y > 0);
    (void)hold(0, 0, 9800, 15000);
    assert(look.x == 0 && look.y == 0);
    /* A shake is one gesture, and it can begin as a pick-up. */
    (void)shake(12);
    assert(shakes == 1);
    (void)hold(0, 0, 9800, 6000);
    assert(shake(8) == MOTION_SHAKEN && shakes == 2);
    (void)hold(0, 0, 9800, 6000);
    /* On its face, and back. A short turn is nothing. */
    assert(hold(0, 0, -9800, 500) != MOTION_FACE_DOWN);
    (void)hold(0, 0, 9800, 6000);
    assert(hold(0, 0, -9800, 1500) == MOTION_FACE_DOWN);
    seen = 0;
    assert(hold(500, 0, -9700, 20000) == MOTION_NONE);
    assert(hold(0, 0, 9800, 300) == MOTION_FACE_UP && seen == 1);
    puts("motion: PASS");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        file, program = Path(work) / 'test.c', Path(work) / 'test'
        file.write_text(TEST)
        subprocess.run([args.cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        '-I', str(HERE), str(file), str(HERE / 'motion.c'), '-o', str(program)], check=True)
        subprocess.run([str(program), 'face down'], check=True)
        subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
