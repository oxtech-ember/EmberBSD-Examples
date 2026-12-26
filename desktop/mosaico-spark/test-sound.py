#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Compute each sound of sound.c, and play them with a model of the speaker."""
import argparse
import os
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
DRIVER = r'''
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <time.h>
#include <unistd.h>
#include "device.h"
#include "settings.h"
#include "sound.h"
struct settings settings;
static int opened, silent, broken;
static uint64_t now_ms = 5000;
int test_clock(clockid_t, struct timespec *);
int test_clock(clockid_t id, struct timespec *now) {
    (void)id;
    now->tv_sec = (time_t)(now_ms / 1000);
    now->tv_nsec = (long)(now_ms % 1000) * 1000000;
    return 0;
}
int device_beeper(int rate) {
    assert(rate == SOUND_RATE);
    if (broken) { errno = EBUSY; return -1; }
    opened++;
    return open("/dev/null", O_WRONLY);
}
void device_silence(int fd) { assert(fd != -1); silent++; }
int main(void) {
    static int16_t samples[SOUND_ROOM + 1];
    for (int i = 0; i < SOUND_COUNT; i++) {
        int peak = 0;
        samples[SOUND_ROOM] = 77;
        const unsigned int length = sound_make((enum sound)i, samples);
        /* A sound is short, is not too loud, and starts and ends without a click. */
        assert(length >= SOUND_RATE / 100 && length <= SOUND_ROOM);
        for (unsigned int k = 0; k < length; k++)
            if (abs(samples[k]) > peak)
                peak = abs(samples[k]);
        assert(peak > 2000 && peak < 24000);
        assert(abs(samples[0]) < 500 && abs(samples[length - 1]) < 500);
        assert(samples[SOUND_ROOM] == 77);
    }
    sound_play(SOUND_TAP);
    assert(opened == 0 && sound_wait() == -1);
    /* The level 0 is silent. */
    settings.sound_kinds = SOUND_ALL;
    sound_play(SOUND_TAP);
    assert(opened == 0);
    settings.sound_level = 50;
    settings.sound_kinds = 1 << KIND_CHARGER;
    sound_play(SOUND_TAP);
    assert(opened == 0);
    /* Each kind has a sound for the settings, also while it is off. */
    for (int i = 0; i < KIND_COUNT; i++) {
        sound_show((enum sound_kind)i);
        assert(sound_wait() > 0);
        sound_stop();
    }
    assert(opened == KIND_COUNT);
    opened = silent = 0;
    settings.sound_kinds = SOUND_ALL;
    /* The speaker stays open for the next sound, which ends this one. */
    sound_play(SOUND_HELLO);
    now_ms += 100;
    sound_play(SOUND_TAP);
    assert(opened == 1 && silent == 1 && sound_wait() > 1000);
    now_ms += 500;
    sound_work();
    sound_play(SOUND_TAP);
    assert(opened == 1 && silent == 1);
    now_ms += 2000;
    assert(sound_wait() == 0);
    sound_work();
    assert(sound_wait() == -1);
    /* The microphone gets the device at once. */
    sound_play(SOUND_PLUG);
    sound_stop();
    assert(opened == 2 && sound_wait() == -1);
    sound_stop();
    broken = 1;
    sound_play(SOUND_PLUG);
    assert(sound_wait() == -1);
    puts("sound: PASS");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    parser.add_argument('--runtime', type=Path, default=HERE.parents[2] / 'EmberBSD-Runtime')
    args = parser.parse_args()
    with tempfile.TemporaryDirectory() as work:
        file, program = Path(work) / 'sound.c', Path(work) / 'sound'
        file.write_text(DRIVER)
        subprocess.run([args.cc, '-std=gnu11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        '-Dclock_gettime=test_clock', '-I', str(HERE), '-I', str(args.runtime / 'qml'),
                        str(HERE / 'sound.c'), str(file), '-o', str(program)], check=True)
        subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
