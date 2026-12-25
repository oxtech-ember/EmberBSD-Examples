#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.
"""Draw the images of Spark and write Spark.qml from Spark.qml.in.

Run it only to change the design. It needs Pillow, cairocffi, NumPy and the
variable fonts Inter, Source Serif 4, Noto Sans SC and Noto Serif SC (SIL Open
Font License). The words come from lang/.
"""
import argparse
import math
from pathlib import Path
import re
import sys

import cairocffi as cairo
import numpy as np
from PIL import Image, ImageDraw, ImageFont

sys.path.insert(0, str(Path(__file__).resolve().parent))
make_lang = __import__("make-lang")

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--fonts", type=Path, required=True)
args = parser.parse_args()
HERE = Path(__file__).resolve().parent
OUT = HERE / "art"
OUT.mkdir(exist_ok=True)

BG, PANEL, EDGE = "#141b1d", "#222c2f", "#34423f"
ORANGE, CREAM, MUTED, MINT, INK = "#ff9560", "#f8f3e8", "#9aa8a6", "#a8f0b8", "#1d1512"
sizes = {}
TEXTS = {code: make_lang.read(code) for code in make_lang.LANGUAGES}


def rgb(text):
    return tuple(int(text[i:i + 2], 16) for i in (1, 3, 5))


def save(name, image):
    image = image.convert("RGB")
    # The compiler packs only images with at most 256 colors.
    if len(image.getcolors(image.width * image.height)) > 256:
        image = image.quantize(256, dither=Image.Dither.NONE).convert("RGB")
    image.save(OUT / f"{name}.png")
    sizes[name] = image.size


def font(face, size):
    """serif: the voice of Spark; sans: facts and controls."""
    path, weight = {
        "serif": ("SourceSerif4.ttf", 420), "italic": ("SourceSerif4-Italic.ttf", 400),
        "sans": ("Inter.ttf", 450),
        "bold": ("Inter.ttf", 620), "zh-serif": ("NotoSerifSC.ttf", 500),
        "zh-sans": ("NotoSansSC.ttf", 430), "zh-bold": ("NotoSansSC.ttf", 600)}[face]
    f = ImageFont.truetype(str(args.fonts / path), size)
    # Optical size and weight, in the order of the file.
    f.set_variation_by_axes([
        weight if axis["maximum"] >= 900 else min(max(size, axis["minimum"]), axis["maximum"])
        for axis in f.get_variation_axes()])
    return f


def face_of(code, face):
    return f"zh-{face}" if code == "zh" else face


def words(name, key, draw, *args, **options):
    """One image for each language. They have one size, because they go to one
    place: a blank image in Spark.qml."""
    images = {code: draw(TEXTS[code][key], *args, code=code, **options) for code in TEXTS}
    width = max(i.width for i in images.values())
    width += width % 2
    height = max(i.height for i in images.values())
    left = options.get("align") == "left"
    for code, image in images.items():
        whole = Image.new("RGB", (width, height), rgb(BG))
        whole.paste(image, (0 if left else (width - image.width) // 2, (height - image.height) // 2))
        save(f"{code}-{name}", whole)
    save(f"blank-{name}", Image.new("RGB", (width, height), rgb(BG)))


def text(value, face, size, color=CREAM, bg=BG, gap=1.22, align="center", code="en"):
    """One image for the lines of a text. It has no margin at the sides."""
    face = face_of(code, face)
    f = font(face, size)
    lines = value.split("\n")
    step = round(size * gap)
    ascent, descent = f.getmetrics()
    boxes = [f.getbbox(line) for line in lines]
    left = min(b[0] for b in boxes)
    width = max(b[2] for b in boxes) - left
    image = Image.new("RGB", (width, step * (len(lines) - 1) + ascent + descent), rgb(bg))
    draw = ImageDraw.Draw(image)
    for i, line in enumerate(lines):
        x = -left + (0 if align == "left" else (width - (boxes[i][2] - boxes[i][0])) // 2)
        draw.text((x, i * step), line, font=f, fill=rgb(color))
    rows = np.flatnonzero((np.asarray(image) != rgb(bg)).any((1, 2)))
    return image.crop((0, rows[0], width, rows[-1] + 1))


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


def button(label, width, height, kind=None, fill=ORANGE, ink=INK, size=22, radius=18, code="en"):
    canvas = Canvas(width, height)
    canvas.set(fill)
    rounded(canvas.c, 0, 0, width, height, radius)
    canvas.c.fill()
    f = font(face_of(code, "bold"), size)
    box = f.getbbox(label) if label else (0, 0, 0, 0)
    total = box[2] - box[0] + ((size + 14 if label else size + 6) if kind else 0)
    x = (width - total) / 2
    if kind:
        glyph = size + 6 if label else 30
        icon(canvas.c, kind, x if label else (width - 30) / 2, (height - glyph) / 2, glyph, ink)
        x += size + 14
    image = canvas.image()
    if label:
        middle = f.getbbox("中" if code == "zh" else "н")
        ImageDraw.Draw(image).text((x - box[0], height / 2 - (middle[1] + middle[3]) / 2), label, font=f, fill=rgb(ink))
    return image


SIZE = 196


def ring():
    """A coil of 30 turns. After 12 degrees it is the same picture, so that four
    images make a rotation without an end."""
    turns, frames = 30, 4
    for frame in range(frames):
        big = 2
        canvas = Canvas(SIZE * big, SIZE * big)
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
    pair("eyes-open", capsule(40))
    pair("eyes-half", capsule(18))
    pair("eyes-shut", capsule(5))
    pair("eyes-happy", happy)


def tab(name, side, empty=False):
    """The place of a slot at the edge of the screen. status.c draws what is in it."""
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


ring()
eyes()
small("wifi", "wifi", 26, CREAM)
small("wifi-off", "wifi", 26, MUTED, extra=True)
small("gear", "gear", 28, CREAM)
save("strip", Image.new("RGB", (480, 40), rgb(BG)))
for side in "left", "right":
    tab(f"{side}-empty", side, True)
    tab(f"{side}-tab", side)

# status.c draws here.
save("status-clock", Image.new("RGB", (60, 26), rgb(BG)))
save("status-power", Image.new("RGB", (90, 26), rgb(BG)))
save("status-traffic", Image.new("RGB", (130, 24), rgb(BG)))
save("slot-picture", Image.new("RGB", (56, 64), rgb(PANEL)))

# The voice of Spark on the main page.
words("hello", "SAY_HELLO", text, "serif", 29)
words("free", "SAY_FREE", text, "serif", 29)
words("deaf", "SAY_DEAF", text, "serif", 29)
words("talk", "DO_TALK", button, 268, 70, "mic")
save("close", button("", 58, 58, "close", PANEL, CREAM))

# The camera.
words("aim", "AIM", text, "bold", 22, align="left")
words("wait", "CAMERA_WAIT", text, "serif", 24, MUTED)
words("none", "CAMERA_NONE", text, "serif", 24, MUTED)
words("shot", "DO_SHOT", button, 268, 66, "camera")
words("use", "DO_USE", button, 268, 66, "check")
words("retake", "DO_RETAKE", button, 126, 66, None, PANEL, CREAM, 19)
save("camera-slot", Image.new("RGB", (288, 288), rgb(BG)))

# The settings draw their own text: names of networks are not known here. The
# fonts and icons are masks in a second scene, Kit.qml.
KIT = HERE / "kit"
KIT.mkdir(exist_ok=True)
ASCII = "".join(map(chr, range(0x20, 0x7f)))
RUSSIAN = "".join(map(chr, range(0x410, 0x450))) + "Ёё«»„“”‘’—–·…№°•±≈×→€₽²−Ω"
HAN = 0x2e80  # letters from here on are squares, and in files of their own
every = {"".join(TEXTS[code].values()) for code in TEXTS}
han = {ch for t in every for ch in t if ord(ch) >= HAN}
titles = "".join(t for code in TEXTS for key, t in TEXTS[code].items() if key.endswith("_TITLE"))
han_titles = {ch for ch in titles if ord(ch) >= HAN}
titles = "".join(ch for ch in titles if ord(ch) < HAN)
header = ["/* Written by make-art.py. */", "struct glyph { uint16_t code, x, y; uint8_t width; int8_t left; uint8_t advance; };"]


def mask(name, image):
    image.convert("RGB").save(KIT / f"{name}.png")


middles = {}
for name, face, size, chars in (("small", "sans", 18, ASCII + RUSSIAN), ("bold", "bold", 21, ASCII + RUSSIAN),
                                ("title", "serif", 30, titles)):
    f = font(face, size)
    ascent, descent = f.getmetrics()
    top = min(f.getbbox(ch)[1] for ch in chars if ch != " ")
    height = max(f.getbbox(ch)[3] for ch in chars) - top
    glyphs, x, y = [], 0, 0
    for ch in sorted(set(chars)):
        box = f.getbbox(ch)
        width = max(box[2] - box[0], 1)
        if x + width > 512:
            x, y = 0, y + height
        glyphs.append((ch, x, y, width, box[0], round(f.getlength(ch))))
        x += width
    atlas = Image.new("L", (512, y + height), 0)
    draw = ImageDraw.Draw(atlas)
    for ch, x, y, width, left, advance in glyphs:
        cell = Image.new("L", (width, height), 0)
        ImageDraw.Draw(cell).text((-left, -top), ch, font=f, fill=255)
        atlas.paste(cell, (x, y))
    mask(f"font-{name}", atlas)
    header.append(f"static const struct glyph font_{name}[] = {{")
    header += [f"\t{{ {ord(ch)}, {x}, {y}, {w}, {l}, {a} }}," for ch, x, y, w, l, a in glyphs]
    header += ["};", f"#define FONT_{name.upper()}_HEIGHT {height}"]
    # The names on the page of the languages are in one line.
    middle = f.getbbox("H")
    middles[name] = (middle[1] + middle[3]) / 2 - top


def han_font(name, face, size, chars):
    """A file has the sorted codes, 16 bits each, and then a square of each
    letter with 2 bits for a pixel, the first one in the high bits."""
    f = font(face, size)
    # Some brackets are higher than the letters and lose a pixel.
    boxes = [f.getbbox(ch) for ch in chars if "一" <= ch < "\ua000"]
    top, bottom = min(b[1] for b in boxes), max(b[3] for b in boxes)
    height = bottom - top
    data, cells = b"", b""
    for ch in sorted(chars):
        cell = Image.new("L", (size, height), 0)
        ImageDraw.Draw(cell).text((0, -top), ch, font=f, fill=255)
        levels = np.minimum((np.asarray(cell).astype(int) + 42) // 85, 3).ravel()
        levels = np.append(levels, np.zeros(-len(levels) % 4, int)).reshape(-1, 4)
        data += ord(ch).to_bytes(2, "little")
        cells += (levels @ [64, 16, 4, 1]).astype(np.uint8).tobytes()
    (KIT / f"han-{name}.bin").write_bytes(data + cells)
    middle = f.getbbox("中")
    y = round(middles[name] - ((middle[1] + middle[3]) / 2 - top))
    header.extend(f"#define HAN_{name.upper()}_{key} {value}" for key, value in
                  (("COUNT", len(chars)), ("SIZE", size), ("HEIGHT", height), ("TOP", y)))


# The answers of the model can have each letter of GB 2312, the texts here not.
common = {bytes((a, b)).decode("gb2312", "ignore") for a in range(0xa1, 0xf8) for b in range(0xa1, 0xff)}
common = {ch for ch in common if ch and HAN <= ord(ch) < 0xffff and not "\u3040" <= ch < "\u3200"}
han_font("small", "zh-sans", 18, common | han)
han_font("bold", "zh-bold", 21, han)
han_font("title", "zh-serif", 30, han_titles)
ICONS = ("back", "next", "wifi", "lock", "eye", "eye-off", "mic", "camera", "sun", "speaker", "battery", "mind",
         "erase", "shift", "check", "chip", "plug", "warning", "button", "globe")
sheet = Image.new("L", (28 * len(ICONS), 28), 0)
for index, kind in enumerate(ICONS):
    canvas = Canvas(28, 28, "#000000")
    icon(canvas.c, kind, 0, 0, 28, "#ffffff")
    sheet.paste(canvas.image().convert("L"), (28 * index, 0))
mask("icons", sheet)
header.append("enum icon { " + ", ".join("ICON_" + k.upper().replace("-", "_") for k in ICONS) + " };")
(HERE / "kit-data.h").write_text("\n".join(header) + "\n")


def fill(match):
    """{name} is a source with its size; {c:name:center} a centered x."""
    parts = match[1].split(":")
    if parts[0] == "c":
        return str(round(int(parts[2]) - sizes[parts[1]][0] / 2))
    if parts[0] == "w":
        return str(sizes[parts[1]][0])
    return f'source: "art/{parts[0]}.png"'


template = (HERE / "Spark.qml.in").read_text()
used = set(re.findall(r"@([a-z0-9-]+)@", template))
missing = used - sizes.keys()
assert not missing, missing
template = re.sub(r"@(c:[^@]+|w:[^@]+|[a-z0-9-]+)@", fill, template)
(HERE / "Spark.qml").write_text(template)
# The second scene has the words. The compiler gives each image a number.
names = "hello", "free", "deaf", "talk", "aim", "wait", "none", "shot", "use", "retake"
lines = ["// SPDX-License-Identifier: BSD-2-Clause", "// Copyright (c) 2026 EmberBSD contributors.",
         "// The words of Spark in each language. No program shows this scene: spark.c takes its images.",
         "// make-art.py writes this file.", "import QtQuick", "", "Item {", "    width: 480; height: 480"]
for code in TEXTS:
    for name in names:
        lines.append(f'    Image {{ id: {code}{name.capitalize()}; source: "art/{code}-{name}.png" }}')
        used.add(f"{code}-{name}")
(HERE / "Words.qml").write_text("\n".join(lines + ["    MouseArea { anchors.fill: parent }", "}", ""]))
unused = sizes.keys() - used
print("pixels", sum(w * h for n, (w, h) in sizes.items() if n in used), "unused", sorted(unused))
