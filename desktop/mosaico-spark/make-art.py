#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.
"""Draw the images of Spark and write Spark.qml from Spark.qml.in.

Run it only to change the design. It needs Pillow, cairocffi and NumPy.
"""
import math
from pathlib import Path
import re

import cairocffi as cairo
import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
OUT = HERE / "art"
OUT.mkdir(exist_ok=True)

BG, PANEL, EDGE = "#141b1d", "#222c2f", "#34423f"
ORANGE, CREAM, MUTED, MINT, INK = "#ff9560", "#f8f3e8", "#9aa8a6", "#a8f0b8", "#1d1512"
sizes = {}


def rgb(text):
    return tuple(int(text[i:i + 2], 16) for i in (1, 3, 5))


def save(name, image):
    image = image.convert("RGB")
    # The compiler packs only images with at most 256 colors.
    if len(image.getcolors(image.width * image.height)) > 256:
        image = image.quantize(256, dither=Image.Dither.NONE).convert("RGB")
    image.save(OUT / f"{name}.png")
    sizes[name] = image.size


# Icons on a 24 x 24 grid, as strokes.
def icon(c, kind, x, y, size, color, width=1.9, extra=False):
    c.save()
    c.translate(x, y)
    c.scale(size / 24, size / 24)
    c.set_source_rgb(*[v / 255 for v in rgb(color)])
    c.set_line_width(width)
    c.set_line_cap(cairo.LINE_CAP_ROUND)
    c.set_line_join(cairo.LINE_JOIN_ROUND)

    def poly(*points, close=False):
        c.move_to(*points[0])
        for p in points[1:]:
            c.line_to(*p)
        if close:
            c.close_path()
        c.stroke()

    def circle(cx, cy, r, fill=False):
        c.new_sub_path()
        c.arc(cx, cy, r, 0, 2 * math.pi)
        c.fill() if fill else c.stroke()

    def box(x0, y0, w, h, r):
        rounded(c, x0, y0, w, h, r)
        c.stroke()
    if kind == "mic":
        box(9, 3, 6, 11, 3)
        c.arc(12, 11, 6.5, 0, math.pi)
        c.stroke()
        poly((12, 17.5), (12, 21))
    elif kind == "camera":
        poly((3.5, 8), (8, 8), (9.5, 5.5), (14.5, 5.5), (16, 8), (20.5, 8), (20.5, 19), (3.5, 19), close=True)
        circle(12, 13.2, 3.4)
    elif kind == "plus":
        poly((12, 5), (12, 19))
        poly((5, 12), (19, 12))
    elif kind == "chip":
        box(6.5, 6.5, 11, 11, 1.5)
        for t in (9.5, 14.5):
            for a, b in (((t, 3), (t, 6.5)), ((t, 17.5), (t, 21)), ((3, t), (6.5, t)), ((17.5, t), (21, t))):
                poly(a, b)
    elif kind == "plug":
        box(6.5, 8, 11, 6.5, 2)
        poly((9.5, 3.5), (9.5, 8))
        poly((14.5, 3.5), (14.5, 8))
        poly((12, 14.5), (12, 20.5))
    elif kind == "warning":
        poly((12, 4), (21, 19.5), (3, 19.5), close=True)
        poly((12, 10), (12, 14))
        circle(12, 16.7, 1.1, True)
    elif kind == "button":
        box(4, 11, 16, 7.5, 2.5)
        poly((12, 3.5), (12, 8))
        poly((9.8, 6), (12, 8.2), (14.2, 6))
    elif kind == "check":
        poly((5, 12.5), (10, 17.5), (19.5, 7))
    elif kind == "close":
        poly((6.5, 6.5), (17.5, 17.5))
        poly((17.5, 6.5), (6.5, 17.5))
    elif kind == "book":
        poly((12, 6.5), (9.5, 5), (3.5, 5), (3.5, 18), (9.5, 18), (12, 19.5), (14.5, 18), (20.5, 18), (20.5, 5),
             (14.5, 5), (12, 6.5), (12, 19.5))
    elif kind == "wifi":
        for r in (9.5, 5.6):
            c.arc(12, 18.5, r + 2, math.radians(222), math.radians(318))
            c.stroke()
        circle(12, 17.6, 1.7, True)
        if extra:
            poly((4, 4), (20, 20))
    elif kind == "back":
        poly((14.5, 5.5), (8, 12), (14.5, 18.5))
    elif kind == "next":
        poly((9.5, 6), (15.5, 12), (9.5, 18))
    elif kind == "lock":
        box(5.5, 10.5, 13, 9.5, 2.2)
        c.arc(12, 10.5, 4, math.pi, 0)
        c.stroke()
    elif kind in ("eye", "eye-off"):
        c.move_to(2.8, 12)
        c.curve_to(7, 5, 17, 5, 21.2, 12)
        c.curve_to(17, 19, 7, 19, 2.8, 12)
        c.stroke()
        circle(12, 12, 2.9)
        if kind == "eye-off":
            poly((4.5, 4), (19.5, 20))
    elif kind == "gear":
        circle(12, 12, 3.1)
        points = []
        for k in range(8):
            for d, q in ((-13, 6.9), (-8, 9.3), (8, 9.3), (13, 6.9)):
                a = math.radians(45 * k + d)
                points.append((12 + q * math.cos(a), 12 + q * math.sin(a)))
        poly(*points, close=True)
    elif kind == "shield":
        c.move_to(12, 3)
        c.line_to(19, 5.8)
        c.curve_to(19.5, 13, 17, 18, 12, 21)
        c.curve_to(7, 18, 4.5, 13, 5, 5.8)
        c.close_path()
        c.stroke()
        poly((8.8, 12), (11.2, 14.4), (15.4, 9.4))
    elif kind == "sun":
        circle(12, 12, 4)
        for k in range(8):
            a = math.pi * k / 4
            poly((12 + 7 * math.cos(a), 12 + 7 * math.sin(a)), (12 + 9.4 * math.cos(a), 12 + 9.4 * math.sin(a)))
    elif kind == "speaker":
        poly((4, 9.5), (7.5, 9.5), (12, 5.5), (12, 18.5), (7.5, 14.5), (4, 14.5), close=True)
        for q in (3.6, 7):
            c.arc(12.5, 12, q, -0.8, 0.8)
            c.stroke()
    elif kind == "note":
        circle(7, 17.5, 2.6)
        circle(17, 15.5, 2.6)
        poly((9.6, 17.5), (9.6, 6.5), (19.6, 4.5), (19.6, 15.5))
    elif kind == "battery":
        box(2.5, 7.5, 16.5, 9, 2.2)
        poly((21.5, 10.8), (21.5, 13.2))
        poly((6, 11), (6, 13))
        poly((9.5, 11), (9.5, 13))
        poly((13, 11), (13, 13))
    elif kind == "mind":
        circle(12, 12, 8.6)
        poly((9.2, 9.5), (9.2, 13.5))
        poly((14.8, 9.5), (14.8, 13.5))
    elif kind == "globe":
        circle(12, 12, 8.6)
        poly((3.4, 12), (20.6, 12))
        c.save()
        c.translate(12, 12)
        c.scale(0.45, 1)
        c.new_sub_path()
        c.arc(0, 0, 8.6, 0, 2 * math.pi)
        c.restore()
        c.stroke()
    elif kind == "erase":
        poly((8.5, 6), (21, 6), (21, 18), (8.5, 18), (3, 12), close=True)
        poly((11.8, 9.4), (17, 14.6))
        poly((17, 9.4), (11.8, 14.6))
    elif kind == "shift":
        poly((12, 4.5), (4.5, 12.5), (8.5, 12.5), (8.5, 19), (15.5, 19), (15.5, 12.5), (19.5, 12.5), close=True)
    c.restore()


def rounded(c, x, y, w, h, r, sides="lr"):
    c.new_path()
    for side, cx, cy, start in (("r", x + w - r, y + r, -90), ("r", x + w - r, y + h - r, 0),
                                ("l", x + r, y + h - r, 90), ("l", x + r, y + r, 180)):
        if side in sides:
            c.arc(cx, cy, r, math.radians(start), math.radians(start + 90))
        else:
            ex, ey = (x + w if side == "r" else x), (y if start in (-90, 180) else y + h)
            c.line_to(ex, ey)
    c.close_path()


class Canvas:
    def __init__(self, width, height, bg=BG):
        self.surface = cairo.ImageSurface(cairo.FORMAT_RGB24, width, height)
        self.c = cairo.Context(self.surface)
        self.size = width, height
        self.set(bg)
        self.c.paint()

    def set(self, color, alpha=1.0):
        self.c.set_source_rgba(*[v / 255 for v in rgb(color)], alpha)

    def image(self):
        w, h = self.size
        data = np.frombuffer(bytes(self.surface.get_data()), np.uint8).reshape(h, -1, 4)
        return Image.fromarray(data[:, :w, 2::-1].copy())


def button(width, height, kind=None, fill=ORANGE, ink=INK, radius=18, label=True):
    """The place of a label, with an icon at its left or alone."""
    canvas = Canvas(width, height)
    canvas.set(fill)
    rounded(canvas.c, 0, 0, width, height, radius)
    canvas.c.fill()
    if kind:
        glyph = 28 if label else 30
        icon(canvas.c, kind, 22 if label else (width - glyph) / 2, (height - glyph) / 2, glyph, ink)
    return canvas.image()


SIZE = 196


def ring():
    """A coil of 30 turns. After 12 degrees it is the same picture, so that four
    images make a rotation without an end. The fifth one sleeps on the page of the clock."""
    turns, frames = 30, 4
    for frame in range(frames + 1):
        big = 2
        resting = frame == frames
        canvas = Canvas(SIZE * big, SIZE * big, "#000000" if resting else BG)
        c = canvas.c
        c.scale(big, big)
        c.set_line_width(1.15)
        pattern = cairo.LinearGradient(20, 10, SIZE - 30, SIZE - 6)
        for stop, color in ((0, "#ffc491"), (0.45, ORANGE), (1, "#b8431f")):
            pattern.add_color_stop_rgba(stop, *[v / 255 for v in rgb(color)], 0.9)
        c.set_source(pattern)
        for turn in range(turns):
            a = 2 * math.pi * (turn + frame / frames) / turns
            c.new_sub_path()
            c.arc(SIZE / 2 + 17.5 * math.cos(a), SIZE / 2 + 17.5 * math.sin(a), 78, 0, 2 * math.pi)
            c.stroke()
        if resting:
            canvas.set(CREAM)
            for eye in (74, 122):
                rounded(c, eye - 9, 95.5, 18, 5, 2.5)
                c.fill()
            save("ring-rest", canvas.image().resize((148, 148), Image.LANCZOS))
        else:
            save(f"ring{frame}", canvas.image().resize((SIZE, SIZE), Image.LANCZOS))


def eyes():
    def pair(name, paint, w=74, h=44):
        canvas = Canvas(w, h)
        canvas.set(CREAM)
        for cx in (13, w - 13):
            paint(canvas.c, cx, h / 2)
        save(name, canvas.image())

    def capsule(height):
        def paint(c, cx, cy):
            rounded(c, cx - 9, cy - height / 2, 18, height, min(9, height / 2))
            c.fill()
        return paint

    def happy(c, cx, cy):
        c.set_line_width(6.5)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        c.arc(cx, cy + 7, 9.5, math.radians(200), math.radians(340))
        c.stroke()
    def dizzy(c, cx, cy):
        c.set_line_width(6)
        c.set_line_cap(cairo.LINE_CAP_ROUND)
        for side in 1, -1:
            c.move_to(cx - 8, cy - 8 * side)
            c.line_to(cx + 8, cy + 8 * side)
            c.stroke()
    pair("eyes-dizzy", dizzy)
    pair("eyes-open", capsule(40))
    pair("eyes-half", capsule(18))
    pair("eyes-shut", capsule(5))
    pair("eyes-happy", happy)


def tab(name, side, empty=False):
    """The place of a slot at the edge of the screen. Spark.qml puts the icon and the name in it."""
    # Wider than its visible part, so that it can move without a gap.
    w, h = 72, 112
    canvas = Canvas(w, h)
    c = canvas.c
    inner = "r" if side == "left" else "l"
    if empty:
        canvas.set(MUTED, 0.75)
        c.set_line_width(1.6)
        c.set_dash([5, 5])
        rounded(c, 1 if side == "right" else -3, 1, w + 2, h - 2, 20, inner)
        c.stroke()
        c.set_dash([])
        icon(c, "plus", 16 if side == "right" else 28, h / 2 - 14, 28, MUTED)
    else:
        canvas.set(PANEL)
        rounded(c, 0, 0, w, h, 20, inner)
        c.fill()
    save(name, canvas.image())


def small(name, kind, size, color, bg=BG, extra=False):
    canvas = Canvas(size, size, bg)
    icon(canvas.c, kind, 0, 0, size, color, extra=extra)
    save(name, canvas.image())


def digits():
    """The clock is larger than a font of the scene can be."""
    font = ImageFont.truetype(str(HERE / "fonts" / "SourceSerif4.ttf"), 124)
    font.set_variation_by_axes([400, 48])
    for digit in "0123456789":
        image = Image.new("RGB", (64, 96), "#000000")
        ImageDraw.Draw(image).text((32, 90), digit, font=font, fill="#c9c4ba", anchor="ms")
        save(f"digit-{digit}", image)


ring()
eyes()
digits()
small("wifi", "wifi", 26, CREAM)
small("wifi-off", "wifi", 26, MUTED, extra=True)
small("gear", "gear", 28, CREAM)
for side in "left", "right":
    tab(f"{side}-empty", side, True)
    tab(f"{side}-tab", side)

save("close", button(58, 58, "close", PANEL, CREAM, label=False))
save("talk", button(268, 70, "mic"))
save("shot", button(268, 66, "camera"))
save("use", button(268, 66, "check"))
save("retake", button(126, 66, None, PANEL, CREAM))
save("camera-slot", Image.new("RGB", (288, 288), rgb(BG)))



def clear(name, width, height, paint):
    """An image with nothing around the drawing, for any background."""
    surface = cairo.ImageSurface(cairo.FORMAT_ARGB32, width, height)
    paint(cairo.Context(surface))
    data = np.frombuffer(bytes(surface.get_data()), np.uint8).reshape(height, -1, 4)[:, :width].astype(int)
    alpha = data[..., 3:]
    color = np.where(alpha > 0, (data[..., 2::-1] * 255 + alpha // 2) // np.maximum(alpha, 1), 0)
    Image.fromarray(np.concatenate([color, alpha], 2).clip(0, 255).astype(np.uint8)).save(OUT / f"{name}.png")


# The images of the settings. The components use their names directly.
for kind, *colors in (("back", CREAM), ("next", MUTED), ("wifi", ORANGE, MINT, CREAM, MUTED), ("lock", MUTED),
                      ("eye", ORANGE, MUTED), ("eye-off", MUTED), ("camera", ORANGE, CREAM), ("sun", ORANGE),
                      ("speaker", ORANGE, CREAM), ("battery", ORANGE, CREAM), ("mind", ORANGE, CREAM), ("erase", CREAM),
                      ("shift", CREAM, INK), ("check", MINT), ("chip", ORANGE, CREAM), ("plug", ORANGE, CREAM), ("warning", ORANGE),
                      ("button", ORANGE, CREAM), ("globe", ORANGE), ("note", ORANGE)):
    for color in colors:
        word = {ORANGE: "orange", CREAM: "cream", MUTED: "muted", MINT: "mint", INK: "ink"}[color]
        clear(f"icon-{kind}-{word}", 28, 28, lambda c: icon(c, kind, 0, 0, 28, color))


def arrow(c, right):
    c.set_source_rgb(*[v / 255 for v in rgb(ORANGE)])
    c.rectangle(0 if right else 2, 7, 25, 3)
    c.fill()
    for x, y in ((27, 8.5), (18, 0), (18, 17)) if right else ((0, 8.5), (9, 0), (9, 17)):
        c.line_to(x, y)
    c.fill()


for side in "left", "right":
    clear(f"arrow-{side}", 27, 17, lambda c: arrow(c, side == "right"))


def polygon(c, color, *points):
    c.set_source_rgb(*[v / 255 for v in rgb(color)])
    for point in points:
        c.line_to(*point)
    c.close_path()
    c.fill()


def bolt(c):
    polygon(c, BG, (8, 0), (0, 11), (5, 11), (3, 18), (12, 7), (7, 7))
    polygon(c, CREAM, (8, 1), (2, 10), (6, 10), (4, 17), (10, 8), (6, 8))


clear("bolt", 12, 18, bolt)
clear("arrow-up-orange", 10, 13, lambda c: polygon(c, ORANGE, (5, 0), (10, 6), (7, 6), (7, 13), (3, 13), (3, 6), (0, 6)))
clear("arrow-down-mint", 10, 13, lambda c: polygon(c, MINT, (5, 13), (10, 7), (7, 7), (7, 0), (3, 0), (3, 7), (0, 7)))


def fill(match):
    return f'source: "art/{match[1]}.png"'


template = (HERE / "Spark.qml.in").read_text()
used = set(re.findall(r"@([a-z0-9-]+)@", template))
missing = used - sizes.keys()
assert not missing, missing
template = re.sub(r"@([a-z0-9-]+)@", fill, template)
(HERE / "Spark.qml").write_text(template)
unused = sizes.keys() - used
print("pixels", sum(w * h for n, (w, h) in sizes.items() if n in used), "unused", sorted(unused))
