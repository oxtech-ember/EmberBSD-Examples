# Mosaico showcase

`Showcase.qml` shows what the EmberBSD QML profile draws on ESP-Mosaico: a
480 × 480 panel on a RISC-V chip with 16 MB of RAM. It has three pages:

- **EmberBSD**: the mascot moves up and down, blinks and glows, and sparks go up
  around it. Hold it to lift it. It falls back with `Easing.OutBounce`.
- **Orbits**: planets move on ellipses, behind the sun and before it.
- **Motion**: five easing curves move the same ball on the same path.

Touch an icon in the bottom bar to change the page. The pages use `Behavior on x`
and all other motion uses declared `NumberAnimation` and `SequentialAnimation`
objects. The scene has no timer and no application code: the runner is the one
of the [Qt tests](../qml-qt-tests/device/README.md).

## Build and run

Use the build environment of the [Qt test runner](../qml-qt-tests/device/README.md#build):

```sh
sh desktop/mosaico-showcase/build.sh
```

The result is `$OUT/mosaico-showcase`, a static executable of 1.7 MB. Most of it
is image data, which the kernel reads from storage when a page first needs it.
Run it with the display and the pointer device:

```sh
mosaico-showcase /dev/ttyE0 /dev/wsmouse0
```

To start it at boot, see [Start at boot](../qml-qt-tests/device/README.md#start-at-boot).

On ESP-Mosaico the pixel processor draws the images. The median time between
frames is 16 ms on all pages, and a page change draws 41 to 50 frames per second.
A frame takes about 3 ms of processor time. On a system without a pixel
processor the CPU draws, and the same board then needs 33 ms for a frame of the
first page.

## Artwork

`make-art.py` draws the files in `art/` from the EmberBSD logo and the
[Lato](https://www.latofonts.com) fonts (SIL Open Font License). Run it only to
change the artwork:

```sh
python3 make-art.py --logo "$OS_SOURCE/ember/branding/emberbsd-logo.png" \
    --fonts /path/to/lato
```

It needs Pillow and NumPy. It rounds colors to RGB565 with noise, because the
panel has 5 or 6 bits for each color and smooth glows show steps without it.
