#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.
"""Draw the images of the showcase. Run it only to change the artwork.

It needs Pillow, NumPy, the Lato fonts and the EmberBSD logo from the OS tree.
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--logo", type=Path, required=True)
parser.add_argument("--fonts", type=Path, required=True, help="directory with Lato-*.ttf")
args = parser.parse_args()
OUT = Path(__file__).resolve().parent / "art"
RNG = np.random.default_rng(7)
SCALE = 4


def noise(shape):
    """Triangular noise of one step, against bands in RGB565."""
    return RNG.random(shape) - RNG.random(shape)


def save(name, rgb, alpha=None):
    """Quantize to RGB565 here, with dither, so that the compiler loses nothing."""
    steps = np.array([31, 63, 31])
    rgb = np.clip(rgb, 0, 1)
    grain = noise(rgb.shape[:2])[..., None] * 0.5
    level = np.clip(np.rint(rgb * steps + grain), 0, steps).astype(np.uint8)
    pixels = np.stack([level[..., 0] << 3, level[..., 1] << 2, level[..., 2] << 3], -1)
    if alpha is not None:
        plane = np.rint(np.clip(alpha, 0, 1) * 255).astype(np.uint8)
        pixels[plane == 0] = 0
        pixels = np.dstack([pixels, plane])
    Image.fromarray(pixels).save(OUT / name)


def grid(width, height):
    y, x = np.mgrid[0:height, 0:width] + 0.5
    return x, y


def color(text):
    return np.array([int(text[i:i + 2], 16) / 255 for i in (1, 3, 5)])


def smooth(value):
    value = np.clip(value, 0, 1)
    return value * value * (3 - 2 * value)


def glow(name, size, tint, strength, power=2.0, core=None):
    x, y = grid(size, size)
    r = np.hypot(x - size / 2, y - size / 2) / (size / 2)
    alpha = strength * smooth(1 - r) ** power
    # The noise in the alpha plane hides the steps after blending.
    alpha = np.where(alpha > 0.004, alpha + noise(alpha.shape) * 0.018, 0)
    rgb = np.broadcast_to(color(tint), (size, size, 3)).copy()
    if core is not None:
        mix = smooth(1 - r * 2.2)[..., None]
        rgb = rgb * (1 - mix) + color(core) * mix
    save(name, rgb, alpha)


def shadow():
    x, y = grid(150, 26)
    r = np.hypot((x - 75) / 75, (y - 13) / 13)
    save("shadow.png", np.zeros((26, 150, 3)), 0.7 * smooth(1 - r))


def drawn(width, height, paint):
    """Draw a mask at four times the size and reduce it."""
    mask = Image.new("L", (width * SCALE, height * SCALE), 0)
    paint(ImageDraw.Draw(mask), SCALE)
    return np.asarray(mask.resize((width, height), Image.LANCZOS)) / 255


def gradient(width, height, top, bottom):
    t = np.linspace(0, 1, height)[:, None, None]
    return np.broadcast_to(color(top) * (1 - t) + color(bottom) * t, (height, width, 3)).copy()


def background():
    x, y = grid(480, 480)
    t = (y / 480)[..., None]
    rgb = color("#0c0a1c") * (1 - t) + color("#1d0d1c") * t
    for cx, cy, rx, ry, tint, amount in (
            (240, 520, 330, 210, "#c2410c", 0.55), (60, 90, 260, 190, "#3b2a8c", 0.45),
            (430, 150, 220, 230, "#7a1f5c", 0.30)):
        d = np.hypot((x - cx) / rx, (y - cy) / ry)
        rgb = rgb + color(tint) * (amount * smooth(1 - d) ** 1.4)[..., None]
    for _ in range(110):
        cx, cy = RNG.uniform(4, 476), RNG.uniform(4, 400)
        size, light = RNG.uniform(0.6, 1.3), RNG.uniform(0.15, 0.7)
        d = np.hypot(x - cx, y - cy)
        rgb = rgb + (light * np.exp(-(d / size) ** 2))[..., None]
    save("background.png", rgb)


def twinkle():
    x, y = grid(17, 17)
    dx, dy = np.abs(x - 8.5), np.abs(y - 8.5)
    alpha = np.exp(-(dx * 1.6) ** 1.1 - (dy / 2.6) ** 2) + np.exp(-(dy * 1.6) ** 1.1 - (dx / 2.6) ** 2)
    save("twinkle.png", np.ones((17, 17, 3)), np.where(alpha > 0.03, alpha, 0))


def mascot():
    height = 224
    logo = Image.open(args.logo).convert("RGBA")
    logo = logo.crop(logo.getbbox())
    width = round(logo.width * height / logo.height)
    rgba = np.asarray(logo.convert("RGBa").resize((width, height), Image.LANCZOS)
                      .convert("RGBA")) / 255
    save("ember.png", rgba[..., :3], rgba[..., 3])
    # Closed eyes: the face color over each eye, with a short bright arc.
    light = rgba[..., :3].min(-1) > 0.75
    face = np.zeros_like(light)
    face[int(height * 0.60):int(height * 0.80), int(width * 0.28):int(width * 0.82)] = True
    columns = np.flatnonzero((light & face).sum(0) > height * 0.06)
    split = np.flatnonzero(np.diff(columns) > 6)[0]
    spots = []
    for part in (columns[:split + 1], columns[split + 1:]):
        rows = np.flatnonzero((light & face)[:, part].sum(1) > 1)
        spots.append((part[0], rows[0], part[-1], rows[-1]))
    left, top = min(s[0] for s in spots) - 9, min(s[1] for s in spots) - 9
    right, bottom = max(s[2] for s in spots) + 10, max(s[3] for s in spots) + 10
    w, h = int(right - left), int(bottom - top)
    x, y = grid(w, h)
    cover = np.zeros((h, w))
    line = np.zeros((h, w))
    for x0, y0, x1, y1 in spots:
        cx, cy = (x0 + x1 + 1) / 2 - left, (y0 + y1 + 1) / 2 - top
        dx = np.maximum(np.abs(x - cx) - (x1 - x0) / 2 + 3, 0)
        dy = np.maximum(np.abs(y - cy) - (y1 - y0) / 2 + 3, 0)
        cover = np.maximum(cover, 1 - smooth((np.hypot(dx, dy) - 6) / 6))
        arc = cy + 2 + 5 * ((x - cx) / 10) ** 2
        inside = 1 - smooth((np.abs(x - cx) - 9) / 1.5)
        line = np.maximum(line, inside * (1 - smooth((np.abs(y - arc) - 1.2) / 1.4)))
    rgb = color("#2b120f") * (1 - line[..., None]) + line[..., None]
    save("blink.png", rgb, np.maximum(cover, line))
    print("ember", width, height, "blink at", left, top, "size", w, h)


def sphere(name, size, light, dark, bands=0.0, ring=None):
    pad = 14 if ring else 0
    w, h = size + 2 * pad, size
    x, y = grid(w * SCALE, h * SCALE)
    nx = (x / SCALE - w / 2) / (size / 2 - 0.5)
    ny = (y / SCALE - h / 2) / (size / 2 - 0.5)
    r2 = nx ** 2 + ny ** 2
    nz = np.sqrt(np.clip(1 - r2, 0, 1))
    lit = np.clip(-0.55 * nx - 0.55 * ny + 0.63 * nz, 0, 1)
    tone = lit + bands * np.sin(ny * 13 + nx * 1.2) * nz
    mix = np.clip(tone, 0, 1)[..., None]
    rgb = color(dark) * (1 - mix) + color(light) * mix + (lit ** 24)[..., None] * 0.55
    alpha = (r2 <= 1).astype(float)
    if ring:
        e = np.hypot((x / SCALE - w / 2 + (y / SCALE - h / 2) * 0.35) / (w / 2 - 1),
                     (y / SCALE - h / 2) / 7.0)
        band = (np.abs(e - 0.86) < 0.13) & ((r2 > 1) | (ny > 0))
        rgb[band] = color(ring) * (0.8 + 0.2 * np.sin(e[band] * 60))[..., None]
        alpha[band] = 0.92
    def reduce(a):
        return a.reshape(h, SCALE, w, SCALE, -1).mean((1, 3))
    a = reduce(alpha)
    save(name, reduce(rgb * alpha[..., None]) / np.maximum(a, 1e-6), a[..., 0])


def rings():
    w, h = 372, 164
    x, y = grid(w, h)
    alpha = np.zeros((h, w))
    for rx, ry in ((96, 40), (138, 58), (182, 78)):
        d = np.abs(np.hypot((x - w / 2) / rx, (y - h / 2) / ry) - 1)
        # The distance in pixels to the ellipse, from its local gradient.
        g = np.hypot((x - w / 2) / rx ** 2, (y - h / 2) / ry ** 2)
        alpha = np.maximum(alpha, 0.34 * np.clip(1.25 - d / np.maximum(g, 1e-6), 0, 1))
    save("rings.png", np.broadcast_to(color("#ffd7b0"), (h, w, 3)).copy(), alpha)


def text(name, lines, width, height, align="center"):
    alpha = np.zeros((height, width))
    rgb = np.ones((height, width, 3))
    for value, face, size, y, tint, strength in lines:
        font = ImageFont.truetype(str(args.fonts / f"Lato-{face}.ttf"), size,
                                  layout_engine=ImageFont.Layout.BASIC)
        layer = Image.new("L", (width, height), 0)
        draw = ImageDraw.Draw(layer)
        x = (width - draw.textlength(value, font=font)) / 2 if align == "center" else 0
        draw.text((x, y), value, font=font, fill=255)
        plane = np.asarray(layer) / 255 * strength
        rgb[plane > alpha] = color(tint)
        alpha = np.maximum(alpha, plane)
    save(name, rgb, alpha)


def navigation():
    def pill(w, h):
        return drawn(w, h, lambda d, s: d.rounded_rectangle(
            (0, 0, w * s - 1, h * s - 1), radius=h * s // 2, fill=255))
    # camera() draws the final bar. This one keeps the noise sequence.
    w, h = 246, 58
    edge = pill(w, h) - np.pad(pill(w - 2, h - 2), 1)
    save("bar.png", gradient(w, h, "#ffffff", "#ffd9c0"), pill(w, h) * 0.13 + np.clip(edge, 0, 1) * 0.22)
    w, h = 74, 46
    save("marker.png", gradient(w, h, "#ff9a3c", "#f2541b"), pill(w, h))

    def flame(d, s):
        points = [(14, 2), (20, 9), (22.5, 15), (21, 21), (14, 25.5), (7, 21), (5.5, 15), (9, 11), (11, 7)]
        d.polygon([(a * s, b * s) for a, b in points], fill=255)
        d.ellipse((5.5 * s, 9.5 * s, 22.5 * s, 25.5 * s), fill=255)
        d.ellipse((10.5 * s, 15.5 * s, 17.5 * s, 23 * s), fill=0)

    def orbit(d, s):
        d.ellipse((2 * s, 8 * s, 26 * s, 20 * s), outline=255, width=int(2.2 * s))
        d.ellipse((9.5 * s, 9.5 * s, 18.5 * s, 18.5 * s), fill=255)
        d.ellipse((20 * s, 4.5 * s, 26 * s, 10.5 * s), fill=255)

    def curve(d, s):
        points = [(3 + 22 * t, 23 - 18 * (t * t * (3 - 2 * t))) for t in np.linspace(0, 1, 60)]
        d.line([(a * s, b * s) for a, b in points], fill=255, width=int(2.6 * s), joint="curve")
        for a, b in (points[0], points[-1]):
            d.ellipse(((a - 3) * s, (b - 3) * s, (a + 3) * s, (b + 3) * s), fill=255)

    for name, paint in (("flame", flame), ("orbit", orbit), ("curve", curve)):
        save(f"icon-{name}.png", np.ones((28, 28, 3)), drawn(28, 28, paint))


def camera():
    """The camera page. These images are last, so that the noise of the others stays."""
    text("title-camera.png", [("Camera", "Light", 46, 4, "#ffffff", 1.0),
                              ("Live from the sensor, 640x480 at 15 fps", "Regular", 17, 64,
                               "#ffcfae", 0.92)], 400, 92)
    text("camera-wait.png", [("Starting the camera", "Regular", 18, 1, "#ffffff", 0.8)], 200, 25)
    text("camera-none.png", [("No camera", "Regular", 18, 1, "#ffffff", 0.8)], 200, 25)

    def body(d, s):
        d.rounded_rectangle((2 * s, 8 * s, 26 * s, 23.5 * s), radius=3.5 * s, fill=255)
        d.polygon([(a * s, b * s) for a, b in ((9, 8.5), (11, 4.5), (17, 4.5), (19, 8.5))], fill=255)
        d.ellipse((8.8 * s, 10.3 * s, 19.2 * s, 20.7 * s), fill=0)
        d.ellipse((11.2 * s, 12.7 * s, 16.8 * s, 18.3 * s), fill=255)

    save("icon-camera.png", np.ones((28, 28, 3)), drawn(28, 28, body))

    def pill(w, h):
        return drawn(w, h, lambda d, s: d.rounded_rectangle(
            (0, 0, w * s - 1, h * s - 1), radius=h * s // 2, fill=255))

    w, h = 326, 58
    edge = pill(w, h) - np.pad(pill(w - 2, h - 2), 1)
    save("bar.png", gradient(w, h, "#ffffff", "#ffd9c0"), pill(w, h) * 0.13 + np.clip(edge, 0, 1) * 0.22)
    # The program puts the picture here. Only the size of this image is important.
    save("camera-slot.png", np.zeros((288, 288, 3)))


def lanes():
    w = 274
    x, y = grid(w, 6)
    alpha = 0.26 * np.clip(1.6 - np.abs(y - 3), 0, 1) * np.clip(np.minimum(x, w - x) / 2, 0, 1)
    save("lane.png", np.ones((6, w, 3)), alpha)
    for index, tint in enumerate(("#ffd166", "#ff8a3d", "#ff5470", "#b56bff", "#4fb8ff")):
        size = 40
        x, y = grid(size, size)
        r = np.hypot(x - size / 2, y - size / 2)
        body = np.clip(12.5 - r, 0, 1)
        halo = 0.42 * smooth(1 - r / 20) ** 1.2
        shine = np.exp(-(np.hypot(x - 16, y - 15.5) / 4.2) ** 2)[..., None]
        rgb = color(tint) * (1 - 0.7 * shine) + 0.7 * shine
        save(f"ball{index}.png", rgb, np.maximum(body, halo))


OUT.mkdir(exist_ok=True)
background()
twinkle()
mascot()
glow("halo.png", 256, "#ff7a1c", 0.66, 1.1, "#ffb347")
shadow()
for index, (size, tint) in enumerate(((18, "#ffb03a"), (14, "#ff7a2a"), (10, "#ffe08a"))):
    glow(f"spark{index}.png", size, tint, 1.0, 1.1, "#fff6d8")
glow("sun-halo.png", 190, "#ff8a1f", 0.75, 1.5, "#ffc35a")
sphere("sun.png", 62, "#fff0a8", "#ff7a14")
sphere("planet0.png", 22, "#ffc9a0", "#7a2a14")
sphere("planet1.png", 32, "#a8e6ff", "#123c7a", 0.18)
sphere("planet2.png", 40, "#ffe0b0", "#7a4a2a", 0.16, "#e8cfa8")
sphere("moon.png", 10, "#ffffff", "#5a5a6a")
rings()
text("title-ember.png", [("EmberBSD", "Light", 46, 4, "#ffffff", 1.0),
                         ("QML on a RISC-V chip with 16 MB of RAM", "Regular", 17, 64, "#ffcfae", 0.92)], 400, 92)
text("title-orbits.png", [("Orbits", "Light", 46, 4, "#ffffff", 1.0),
                          ("Planets on declared QML animations", "Regular", 17, 64, "#ffcfae", 0.92)], 400, 92)
text("title-motion.png", [("Motion", "Light", 46, 4, "#ffffff", 1.0),
                          ("The same path with five easing curves", "Regular", 17, 64, "#ffcfae", 0.92)], 400, 92)
for index, value in enumerate(("Linear", "InOutSine", "OutCubic", "OutBack", "OutBounce")):
    text(f"label{index}.png", [(value, "Regular", 18, 1, "#ffffff", 0.9)], 96, 25, "left")
navigation()
lanes()
camera()
