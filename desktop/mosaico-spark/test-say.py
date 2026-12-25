#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Give say.c a stream of samples and compare what the speaker gets."""
import argparse
import base64
from pathlib import Path
import random
import struct
import subprocess
import tempfile
import time

HERE = Path(__file__).resolve().parent
DRIVER = r'''
#include <fcntl.h>
#include <stdio.h>
#include <unistd.h>
#include "device.h"
#include "say.h"
int device_speaker(int rate) {
    fprintf(stderr, "%d", rate);
    return open(getenv("SOUND"), O_WRONLY | O_CREAT | O_TRUNC, 0600);
}
int device_drain(int fd) { (void)fd; fprintf(stderr, " drained"); return 0; }
void device_silence(int fd) { (void)fd; (void)!write(2, " silent", 7); }
int main(int argc, char **argv) { return argc == 2 ? say_main(argv[1]) : 2; }
'''


def lines(data, sizes, escape=False):
    out, at = [], 0
    while at < len(data):
        size = next(sizes)
        out.append(base64.b64encode(data[at:at + size]))
        at += size
    text = b'\n'.join(out) + b'\n'
    return text.replace(b'/', b'\\/') if escape else text


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='cc')
    cc = parser.parse_args().cc
    rng = random.Random(1)
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        (work / 'driver.c').write_text('#include <stdlib.h>\n' + DRIVER)
        subprocess.run([
            cc, '-std=gnu11', '-g', '-Wall', '-Wextra', '-Werror',
            '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
            f'-DSAY_STATE="{work}/speech"', f'-I{HERE}', HERE / 'say.c', work / 'driver.c', '-o', work / 'test'],
            check=True)

        def play(text, rate='24000'):
            (work / 'sound').unlink(missing_ok=True)
            run = subprocess.run([work / 'test', rate], input=text,
                                 stderr=subprocess.PIPE,
                                 env={'SOUND': str(work / 'sound')})
            assert run.returncode in (0, 1), run.stderr.decode()
            sound = work / 'sound'
            return (run.returncode, run.stderr.decode(),
                    sound.read_bytes() if sound.exists() else b'')

        for length in (2, 10, 510, 512, 514, 43198, 43200, 43202, 200000):
            data = rng.randbytes(length)
            for escape in (False, True):
                text = lines(data, iter(lambda: rng.choice((1, 2, 3, 100, 4001)), 0), escape)
                assert play(text + b'.\nmore') == (0, '24000 drained', data), length
                assert play(text) == (0, '24000 drained', data), length
        data = rng.randbytes(90000)
        header = (b'RIFF' + struct.pack('<I', 0) + b'WAVEfmt ' +
                  struct.pack('<IHHIIHH', 16, 1, 1, 22050, 44100, 2, 16) +
                  b'LIST' + struct.pack('<I', 200) + b'abcd' * 50 + b'data' + struct.pack('<I', 0))
        text = lines(header + data, iter(lambda: 1000, 0))
        assert play(text + b'.') == (0, '22050 drained', data)
        assert play(b'.\n') == (0, '', b'')
        assert play(b'') == (0, '', b'')
        assert play(b'\\u002b\n') == (1, '', b'')
        with subprocess.Popen([work / 'test', '24000'], stdin=subprocess.PIPE,
                              stderr=subprocess.PIPE,
                              env={'SOUND': str(work / 'sound')}) as run:
            run.stdin.write(lines(data, iter(lambda: 3000, 0)))
            run.stdin.flush()
            assert run.stderr.read(5) == b'24000'
            time.sleep(0.1)  # until the program has the speaker
            run.terminate()
            assert run.stderr.read() == b' silent' and run.wait() == 1
        # If the sound stops for longer than the reserve, the player collects a
        # larger reserve, then it continues without a loss.
        with subprocess.Popen([work / 'test', '8000'], stdin=subprocess.PIPE,
                              stderr=subprocess.PIPE,
                              env={'SOUND': str(work / 'sound')}) as run:
            def give(first, last):
                run.stdin.write(lines(data[first:last], iter(lambda: 3000, 0)))
                run.stdin.flush()
                time.sleep(0.3)
                return (work / 'sound').stat().st_size
            def state():
                return (work / 'speech').read_bytes()[0]
            assert give(0, 15000) >= 14400 and state() == 100
            time.sleep(1.2)
            assert state() == 1  # also if nothing comes
            before = give(15000, 21000)
            assert state() == 10
            assert before <= 15000 and give(21000, 69000) == before
            assert give(69000, 78000) > 72000 and state() == 100
            run.stdin.write(lines(data[78000:], iter(lambda: 3000, 0)) + b'.\n')
            run.stdin.close()
            assert run.stderr.read() == b'8000 drained' and run.wait() == 0
            assert (work / 'sound').read_bytes() == data
        assert play(b'AAAA!') == (1, '', b'')
        assert play(b'AA=A\n') == (1, '', b'')
        assert play(b'AAAA\n', '7') == (1, '', b'')
        for _ in range(300):
            text = bytes(rng.choice(b'AZaz09+/=\\\n.RIFF') for _ in range(rng.randrange(600)))
            play(text)
            play(lines(b'RIFF' + rng.randbytes(rng.randrange(400)), iter(lambda: 50, 0)))
    print('PASS say: samples, header, end and damaged input')


if __name__ == '__main__':
    main()
