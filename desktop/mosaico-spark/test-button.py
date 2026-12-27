#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Press the orange button of spark.c with a model of the panel."""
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
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include "motion.h"
enum job { JOB_QUESTION, JOB_PICTURE, JOB_SCREEN };
enum mood { MOOD_CALM, MOOD_LISTENS, MOOD_WAITS, MOOD_THINKS, MOOD_SPEAKS };
enum { CAMERA_HELD = 1, P_resting };
#define P(name) P_##name
static struct { int button, brightness, nap; } settings = { JOB_SCREEN, 80, 1 };
static struct {
    void *ui; enum page page; enum mood mood; enum light light; int covered, off;
    uint64_t now, touched_at, ring_at, blink_at, spin_until, fade_at, nap_at, woken_until;
    int shines, from, to, step;
} spark;
static int panel = 80, fixed, clock_shows, asked, looked, steps;
static int device_brightness(int percent) { if (fixed) return -1; panel = percent; return 0; }
static int radio_sleeps;
static void device_radio_sleep(int on) { radio_sleeps = on; }
static void status_rest(int on) { clock_shows = on; }
static int eqml_ui_set_int(void *ui, size_t p, int v) { (void)ui; assert(p == P_resting); clock_shows = v; return 0; }
static void ask(int photo) { (void)photo; asked++; }
static void look(void) { looked++; }
static void talk_press(uint64_t now) { (void)now; steps++; }
static void handle(enum event e) { (void)e; steps++; }
static int camera_state(void) { return 0; }
static void settings_close(void *ui) { (void)ui; }
static void hop(int height) { (void)height; }
enum sound { SOUND_DIZZY, SOUND_HEY, SOUND_PEEK };
static int sounds;
static void sound_play(enum sound s) { (void)s; sounds++; }
static void set_eyes(enum eyes e, uint32_t ms) { (void)e; (void)ms; }
static void say(enum speech s) { (void)s; }
struct power { int percent, milliamps, centivolts; };
static int plugged, gauge = 390, playing = -1, naps, nap_error, looks;
static int status_battery(struct power *p) { p->centivolts = gauge; return plugged; }
static void status_power_again(void) { looks++; }
static int sound_wait(void) { return playing; }
static int device_nap(int seconds, uint64_t *now) {
    assert(seconds == NAP_SECONDS && panel == 0);
    naps++; if (nap_error != -1) *now += 4000;
    return nap_error; }
'''
MAIN = r'''
int main(void) {
    spark.fade_at = NEVER;
    /* Off and on again. The motion of the press does not wake the panel. */
    press();
    assert(panel == 0 && radio_sleeps && spark.light == DARK && asked + looked == 0);
    react(MOTION_PICKED); react(MOTION_SHAKEN); react(MOTION_FACE_DOWN); react(MOTION_FACE_UP);
    assert(panel == 0 && !spark.covered);
    press();
    assert(panel == 80 && !radio_sleeps && spark.light == AWAKE && !spark.off);
    /* The clock goes off, too, and after a touch the motion works again. */
    rest(RESTING);
    assert(panel == REST_BRIGHTNESS && clock_shows);
    press();
    assert(panel == 0 && !clock_shows);
    wake();
    rest(DARK);
    react(MOTION_PICKED);
    assert(panel == 80 && spark.light == AWAKE);
    /* A conversation and the camera go on. */
    spark.page = ASK; spark.mood = MOOD_LISTENS;
    press();
    assert(steps == 1 && panel == 80);
    spark.mood = MOOD_CALM;
    press();
    assert(steps == 1 && panel == 0);
    press();
    spark.page = LOOK;
    press();
    assert(steps == 2 && panel == 80);
    /* Without a control of the light nothing happens. */
    spark.page = HOME; fixed = 1;
    press();
    assert(spark.light == AWAKE && !spark.off);
    fixed = 0;
    /* The other jobs also wake the panel. */
    settings.button = JOB_QUESTION; rest(DARK); press();
    assert(asked == 1 && panel == 80);
    settings.button = JOB_PICTURE; press();
    assert(looked == 1 && asked == 1);
    /* A minute after the dark the board sleeps, and again after a short look. */
    spark.nap_at = NEVER; rest(DARK);
    spark.now += NAP_MS - 1; nap_step();
    assert(naps == 0);
    spark.now++; nap_step();
    assert(naps == 1 && looks == 1);
    nap_step();
    assert(naps == 1);
    spark.now += NAP_AGAIN_MS; nap_step();
    assert(naps == 2);
    /* Not with the charger, without a battery, with a sound, in a conversation. */
#define NO_NAP(on, off) do { on; spark.now += NAP_AGAIN_MS; nap_step(); assert(naps == 2); off; } while (0)
    NO_NAP(plugged = 1, plugged = 0);
    NO_NAP(gauge = 0, gauge = 390);
    NO_NAP(playing = 5, playing = -1);
    NO_NAP(spark.page = ASK, spark.page = HOME);
    NO_NAP(settings.nap = 0, settings.nap = 1);
    /* Later again if it is busy. A kernel without the sleep: one attempt. The clock and the light stop it. */
    nap_error = -1; errno = EBUSY; spark.now += NAP_AGAIN_MS; nap_step();
    assert(naps == 3 && spark.nap_at == spark.now + NAP_BUSY_MS);
    errno = ENOENT; spark.now += NAP_BUSY_MS; nap_step();
    assert(naps == 4 && spark.nap_at == NEVER);
    wake(); rest(RESTING);
    assert(spark.nap_at == NEVER);
    rest(DARK);
    assert(spark.nap_at == spark.now + NAP_MS);
    wake();
    assert(spark.nap_at == NEVER);
    /* A short touch ends the sleep and is lost, so the wakeup itself is enough. */
    rest(DARK); nap_error = 1; spark.now += NAP_MS; nap_step();
    assert(naps == 5 && panel == 80 && spark.nap_at == NEVER);
    /* The press that ended the sleep does not make the screen dark again. */
    settings.button = JOB_SCREEN; spark.now += NAP_WOKEN_MS / 2;
    press();
    assert(panel == 80);
    press();
    assert(panel == 0);
    /* After some seconds it is a new press. */
    spark.now += NAP_MS; nap_step();
    assert(naps == 6 && panel == 80);
    spark.now += NAP_WOKEN_MS;
    press();
    assert(panel == 0);
    /* After the time alone the screen stays dark. */
    nap_error = 0; spark.now += NAP_MS; nap_step();
    assert(naps == 7 && panel == 0 && spark.nap_at == spark.now - 4000 + NAP_AGAIN_MS);
    /* On the table it does not light. There a new press is not the old one. */
    nap_error = 1; spark.covered = 1; spark.now += NAP_MS; nap_step();
    assert(naps == 8 && panel == 0);
    spark.covered = 0; spark.now += NAP_MS; nap_step(); rest(DARK); press();
    assert(naps == 9 && panel == 80);
    puts("button: PASS");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--cc', default=os.environ.get('CC', 'cc'))
    args = parser.parse_args()
    source = (HERE / 'spark.c').read_text()
    enums = ''.join(re.findall(r'^#define (?:REST_BRIGHTNESS|FADE_|NAP_|NEVER).*\n|^enum \w+ \{.*\};\n', source, re.M))
    functions = ''.join(re.search(r'static \w+\n' + name + r'\(.*?\n}\n', source, re.S)[0]
                        for name in ('shine', 'fade_step', 'rest', 'wake', 'busy', 'press', 'react', 'nap_step'))
    # Each change of the light has its end here before the next check.
    functions += '''static void fade(void) {
    int last = panel;
    while (spark.fade_at != NEVER) {
        fade_step();
        assert(spark.from < spark.to ? panel >= last || last <= 1 : panel <= last);
        last = panel;
    }
}
static void press_fade(void) { press(); fade(); }
static void rest_fade(enum light l) { rest(l); fade(); }
static void react_fade(enum motion m) { react(m); fade(); }
static void wake_fade(void) { wake(); fade(); }
static void nap_fade(void) { nap_step(); fade(); }
#define press press_fade
#define rest rest_fade
#define react react_fade
#define wake wake_fade
#define nap_step nap_fade
'''
    driver = DRIVER.replace('enum job {', enums + 'enum job {', 1)
    with tempfile.TemporaryDirectory() as work:
        file, program = Path(work) / 'button.c', Path(work) / 'button'
        file.write_text(driver + functions + MAIN)
        subprocess.run([args.cc, '-std=c11', '-Wall', '-Wextra', '-Werror', '-fsanitize=address,undefined',
                        '-I', str(HERE), str(file), '-o', str(program)], check=True)
        subprocess.run([str(program)], check=True)


if __name__ == '__main__':
    main()
