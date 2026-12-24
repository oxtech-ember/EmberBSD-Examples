#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Encode a camera frame with jpeg.c and compare it with the live picture."""
import argparse
from pathlib import Path
import subprocess
import tempfile

import numpy as np
from PIL import Image

HERE = Path(__file__).resolve().parent
SHOWCASE = HERE.parent / 'mosaico-showcase'
DRIVER = r'''
#include <stdio.h>
#include <stdlib.h>
#include "camera-picture.h"
#include "jpeg.h"
int main(int argc, char **argv) {
    static uint8_t frame[CAMERA_BYTES];
    static uint16_t picture[PICTURE_WIDTH * PICTURE_HEIGHT];
    FILE *in = fopen(argv[1], "rb"), *jpeg = fopen(argv[2], "wb");
    FILE *live = fopen(argv[3], "wb");
    if (argc != 4 || fread(frame, 1, sizeof(frame), in) != sizeof(frame) ||
        jpeg_write(jpeg, frame) != 0 || fclose(jpeg) != 0)
        return 1;
    camera_picture(frame, picture);
    return fwrite(picture, 2, PICTURE_WIDTH * PICTURE_HEIGHT, live) !=
        PICTURE_WIDTH * PICTURE_HEIGHT || fclose(live) != 0;
}
'''


def frames():
    y, x = np.mgrid[0:480, 0:640].astype(float)
    # Smooth colors with a dark bar and a bright corner: no symmetry.
    luma = 60 + x / 8 + y / 12 + 30 * np.sin(x / 23) * np.cos(y / 31)
    luma[100:140, 200:500] = 30
    luma[40:120, 100:180] = 220
    yield 'scene', luma, 128 + 50 * np.sin(x / 90), 128 + 50 * np.cos(y / 70), 30
    for name, value in (('black', 0), ('white', 255)):
        yield name, np.full_like(luma, value), np.full_like(luma, 128), np.full_like(luma, 128), 40
    noise = np.random.default_rng(1).integers(0, 256, (3, 480, 640))
    yield 'noise', *noise.astype(float), None


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='cc')
    cc = parser.parse_args().cc
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        (work / 'driver.c').write_text(DRIVER)
        subprocess.run([
            cc, '-std=c11', '-O1', '-Wall', '-Wextra', '-Werror',
            '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
            f'-I{HERE}', f'-I{SHOWCASE}', HERE / 'jpeg.c',
            SHOWCASE / 'camera-picture.c', work / 'driver.c',
            '-o', work / 'test'], check=True)
        for name, luma, blue, red, least in frames():
            frame = np.empty((480, 640, 2), np.uint8)
            frame[..., 1] = np.clip(luma, 0, 255)
            frame[:, 0::2, 0] = np.clip(blue[:, 0::2], 0, 255)
            frame[:, 1::2, 0] = np.clip(red[:, 0::2], 0, 255)
            (work / 'frame').write_bytes(frame.tobytes())
            subprocess.run([work / 'test', work / 'frame', work / 'jpeg',
                            work / 'live'], check=True)
            image = Image.open(work / 'jpeg')
            image.load()
            assert image.size == (480, 480) and image.format == 'JPEG'
            size = (work / 'jpeg').stat().st_size
            if least is None:
                assert size < 400000
                continue
            small = np.asarray(image.convert('RGB').resize((288, 288), Image.BOX)).astype(float)
            live = np.fromfile(work / 'live', '<u2').reshape(288, 288)
            live = np.stack([(live >> 11) * 255 / 31, (live >> 5 & 63) * 255 / 63,
                             (live & 31) * 255 / 31], -1)
            quality = 10 * np.log10(255 ** 2 / max(np.mean((small - live) ** 2), 1e-3))
            assert quality > least, (name, quality)
            print(f'{name}: {size} bytes, {quality:.0f} dB')
    print('PASS jpeg: size, orientation and colors')


if __name__ == '__main__':
    main()
