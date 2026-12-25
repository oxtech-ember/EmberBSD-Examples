#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
"""Take a picture with camera.c and a false camera. The program must close the
camera, which has most of the memory, before it writes the file."""
import argparse
from pathlib import Path
import subprocess
import tempfile

HERE = Path(__file__).resolve().parent
SHOWCASE = HERE.parent / 'mosaico-showcase'
NODES = '''#include "eqml.h"
enum { eqml_spark_node_cameraPicture, eqml_spark_node_cameraNone,
    eqml_spark_node_cameraWait };
static const struct eqml_scene eqml_spark;
'''
VIDEO = r'''
#include <stdint.h>
enum v4l2_buf_type { V4L2_BUF_TYPE_VIDEO_CAPTURE = 1 };
enum { V4L2_MEMORY_MMAP = 1, V4L2_PIX_FMT_UYVY = 1, V4L2_BUF_FLAG_ERROR = 64 };
struct v4l2_pix_format { uint32_t width, height, pixelformat, bytesperline,
    sizeimage; };
struct v4l2_format { uint32_t type; union { struct v4l2_pix_format pix; } fmt; };
struct v4l2_requestbuffers { uint32_t count, type, memory; };
struct v4l2_buffer { uint32_t index, type, bytesused, flags, memory, length;
    union { uint32_t offset; } m; };
enum { VIDIOC_G_FMT = 1, VIDIOC_REQBUFS, VIDIOC_QUERYBUF, VIDIOC_QBUF,
    VIDIOC_DQBUF, VIDIOC_STREAMON, VIDIOC_STREAMOFF };
int false_ioctl(int, unsigned long, void *);
#define ioctl false_ioctl
'''
DRIVER = r'''
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/videoio.h>
#include <assert.h>
#include <errno.h>
#include <fcntl.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include "camera.h"
#include "camera-picture.h"
#include "jpeg.h"
static uint8_t frames[2][CAMERA_BYTES];
static int device = -1, mapped, streams, ready, files;
int false_open(const char *path, int flags, ...) {
    if (strcmp(path, "/dev/video0") == 0)
        return device = open("/dev/null", O_RDONLY);
    assert(device == -1 && mapped == 0 && !streams);
    files++;
    return open(path, flags, 0600);
}
int false_close(int fd) {
    if (fd == device) { assert(mapped == 0); device = -1; }
    return close(fd);
}
void *false_mmap(void *a, size_t n, int p, int f, int fd, off_t at) {
    (void)a; (void)n; (void)p; (void)f; assert(fd == device);
    mapped++; return frames[at];
}
int false_munmap(void *p, size_t n) { (void)p; (void)n; mapped--; return 0; }
int false_ioctl(int fd, unsigned long command, void *data) {
    struct v4l2_buffer *b = data;
    assert(fd == device);
    switch (command) {
    case VIDIOC_G_FMT:
        ((struct v4l2_format *)data)->fmt.pix = (struct v4l2_pix_format){
            CAMERA_WIDTH, CAMERA_HEIGHT, V4L2_PIX_FMT_UYVY,
            CAMERA_WIDTH * 2, CAMERA_BYTES };
        break;
    case VIDIOC_QUERYBUF: b->length = CAMERA_BYTES; b->m.offset = b->index; break;
    case VIDIOC_DQBUF:
        if (!ready) { errno = EAGAIN; return -1; }
        ready = 0; b->index = 0; b->bytesused = CAMERA_BYTES; b->flags = 0;
        break;
    case VIDIOC_STREAMON: streams = 1; break;
    case VIDIOC_STREAMOFF: streams = 0; break;
    }
    return 0;
}
int eqml_ui_set_visible(struct eqml_ui *u, size_t n, int on)
{ (void)u; (void)n; (void)on; return 0; }
int eqml_ui_set_bitmap(struct eqml_ui *u, size_t n, const struct eqml_bitmap *b)
{ (void)u; (void)n; (void)b; return 0; }
static uint64_t now = 1000;
static void frame(void) {
    struct pollfd p = { .fd = -1 };
    now += 400; ready = 1;
    (void)camera_wait(&p, now); p.revents = POLLIN;
    assert(camera_work(NULL, &p, now) >= 0);
}
static void live(void) {
    camera_show(1); frame(); now += 400; frame(); frame();
    assert(camera_state() == CAMERA_LIVE);
}
int main(int argc, char **argv) {
    char *want, *got; size_t size; FILE *f;
    assert(argc == 2);
    for (size_t i = 0; i < CAMERA_BYTES; i++) frames[0][i] = (uint8_t)(i * 7 >> 5);
    assert(camera_start(NULL) == 0);
    /* The user takes another picture, then uses it. */
    live(); camera_shoot(argv[1]); frame();
    assert(camera_state() == CAMERA_HELD && device != -1 && files == 0);
    camera_release(); frame();
    camera_shoot(argv[1]); frame();
    f = open_memstream(&want, &size); assert(jpeg_write(f, frames[0]) == 0); fclose(f);
    memset(frames[0], 0, CAMERA_BYTES); frame(); /* the held picture stays */
    camera_finish();
    assert(files == 1 && device == -1 && camera_state() == CAMERA_OFF);
    got = malloc(size + 1); f = fopen(argv[1], "rb"); assert(f != NULL);
    assert(fread(got, 1, size + 1, f) == size && memcmp(got, want, size) == 0);
    fclose(f); free(got); free(want);
    /* A demonstration and a page that closes write nothing. */
    live(); camera_shoot(NULL); frame(); camera_finish();
    live(); camera_shoot(argv[1]); frame(); camera_show(0); frame(); frame();
    assert(files == 1 && device == -1);
    puts("PASS photo: the camera closes before the file is written");
    return 0;
}
'''


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--cc', default='cc')
    parser.add_argument('--runtime', required=True, type=Path,
                        help='checkout of EmberBSD-Runtime')
    a = parser.parse_args()
    with tempfile.TemporaryDirectory() as directory:
        work = Path(directory)
        (work / 'sys').mkdir()
        (work / 'sys/videoio.h').write_text(VIDEO)
        (work / 'mosaico-spark.h').write_text(NODES)
        (work / 'driver.c').write_text(DRIVER)
        flags = ['-std=gnu11', '-g', '-Wall', '-Wextra', '-Werror',
                 '-fsanitize=address,undefined', '-fno-sanitize-recover=all',
                 f'-I{work}', f'-I{HERE}', f'-I{SHOWCASE}',
                 f'-I{a.runtime.resolve() / "qml"}']
        subprocess.run([a.cc, *flags, '-Dopen=false_open', '-Dclose=false_close',
                        '-Dmmap=false_mmap', '-Dmunmap=false_munmap',
                        '-include', 'fcntl.h', '-include', 'unistd.h',
                        '-include', 'sys/mman.h', '-c', HERE / 'camera.c',
                        '-o', work / 'camera.o'], check=True)
        subprocess.run([a.cc, *flags, work / 'driver.c', HERE / 'jpeg.c',
                        SHOWCASE / 'camera-picture.c', work / 'camera.o',
                        '-o', work / 'test'], check=True)
        subprocess.run([work / 'test', work / 'photo.jpg'], check=True)


if __name__ == '__main__':
    main()
