#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.
"""Draw the images of the Spark mock-up and write Spark.qml from Spark.qml.in.

Run it only to change the design. It needs Pillow, cairocffi, NumPy and the
variable fonts Inter and Source Serif 4 (SIL Open Font License).
"""
import argparse
import math
from pathlib import Path
import re

import cairocffi as cairo
import numpy as np
from PIL import Image, ImageDraw, ImageFont

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("--fonts", type=Path, required=True)
args = parser.parse_args()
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


def font(face, size):
    """serif: the voice of Spark; sans: facts and controls."""
    path, weight = {
        "serif": ("SourceSerif4.ttf", 420), "italic": ("SourceSerif4-Italic.ttf", 400),
        "mark": ("SourceSerif4-Italic.ttf", 700), "sans": ("Inter.ttf", 450),
        "bold": ("Inter.ttf", 620)}[face]
    f = ImageFont.truetype(str(args.fonts / path), size)
    # Optical size and weight, in the order of the file.
    f.set_variation_by_axes([
        weight if axis["maximum"] >= 900 else min(max(size, axis["minimum"]), axis["maximum"])
        for axis in f.get_variation_axes()])
    return f


def text(name, value, face, size, color=CREAM, bg=BG, gap=1.22, align="left"):
    """One image for the lines of a text. It has no margin at the sides."""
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
    save(name, image.crop((0, rows[0], width, rows[-1] + 1)))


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
    elif kind == "car":
        poly((3, 16.5), (3, 12.5), (5.5, 11.5), (7.5, 7), (16, 7), (18.8, 11.5), (21, 12.5), (21, 16.5), close=True)
        circle(7.5, 17, 1.9)
        circle(16.5, 17, 1.9)
    elif kind == "meter":
        box(5, 3, 14, 18, 2.5)
        poly((8, 7.5), (16, 7.5))
        circle(12, 14.5, 3)
        poly((12, 14.5), (13.8, 12.8))
    elif kind == "chip":
        box(6.5, 6.5, 11, 11, 1.5)
        for t in (9.5, 14.5):
            for a, b in (((t, 3), (t, 6.5)), ((t, 17.5), (t, 21)), ((3, t), (6.5, t)), ((17.5, t), (21, t))):
                poly(a, b)
    elif kind == "check":
        poly((5, 12.5), (10, 17.5), (19.5, 7))
    elif kind == "close":
        poly((6.5, 6.5), (17.5, 17.5))
        poly((17.5, 6.5), (6.5, 17.5))
    elif kind == "book":
        poly((12, 6.5), (9.5, 5), (3.5, 5), (3.5, 18), (9.5, 18), (12, 19.5), (14.5, 18), (20.5, 18), (20.5, 5),
             (14.5, 5), (12, 6.5), (12, 19.5))
    elif kind == "pulse":
        poly((2.5, 12.5), (7, 12.5), (9.5, 6), (13.5, 18.5), (16, 12.5), (21.5, 12.5))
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


def button(name, width, height, label, kind=None, fill=ORANGE, ink=INK, size=22, radius=18):
    canvas = Canvas(width, height)
    canvas.set(fill)
    rounded(canvas.c, 0, 0, width, height, radius)
    canvas.c.fill()
    f = font("bold", size)
    box = f.getbbox(label) if label else (0, 0, 0, 0)
    total = box[2] - box[0] + ((size + 14 if label else size + 6) if kind else 0)
    x = (width - total) / 2
    if kind:
        glyph = size + 6 if label else 30
        icon(canvas.c, kind, x if label else (width - 30) / 2, (height - glyph) / 2, glyph, ink)
        x += size + 14
    image = canvas.image()
    if label:
        middle = f.getbbox("н")
        ImageDraw.Draw(image).text((x - box[0], height / 2 - (middle[1] + middle[3]) / 2), label, font=f, fill=rgb(ink))
    save(name, image)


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


def avatar(name, happy=False):
    big, size = 4, 60
    canvas = Canvas(size * big, size * big)
    c = canvas.c
    c.scale(big, big)
    c.set_line_width(0.9)
    canvas.set(ORANGE)
    for turn in range(16):
        a = 2 * math.pi * turn / 16
        c.new_sub_path()
        c.arc(30 + 5.2 * math.cos(a), 30 + 5.2 * math.sin(a), 24, 0, 2 * math.pi)
        c.stroke()
    canvas.set(CREAM)
    for cx in (24, 36):
        if happy:
            c.set_line_width(2.6)
            c.set_line_cap(cairo.LINE_CAP_ROUND)
            c.arc(cx, 32, 3.6, math.radians(200), math.radians(340))
            c.stroke()
        else:
            rounded(c, cx - 3, 23.5, 6, 13, 3)
            c.fill()
    save(name, canvas.image().resize((size, size), Image.LANCZOS))


def tab(name, kind, side, live, empty=False):
    """A module on the edge of the screen, at the place of its real slot."""
    # Wider than its visible part, so that it can move without a gap.
    w, h = 72, 112
    canvas = Canvas(w, h)
    c = canvas.c
    inner = "r" if side == "left" else "l"
    if empty:
        canvas.set(MUTED, 0.75)
        c.set_line_width(1.6)
        c.set_dash([5, 5])
        rounded(c, 1, 1, w + 2, h - 2, 20, inner)
        c.stroke()
        c.set_dash([])
        icon(c, kind, 16, h / 2 - 14, 28, MUTED)
    else:
        canvas.set(PANEL)
        rounded(c, 0, 0, w, h, 20, inner)
        c.fill()
        shift = 12 if side == "left" else 0
        icon(c, kind, 15 + shift, 28, 30, CREAM)
        canvas.set(MINT if live else MUTED)
        c.arc(30 + shift, 82, 4.5, 0, 2 * math.pi)
        c.fill()
    save(name, canvas.image())


def row(name, kind, title, note):
    """The middle of a wide row. Its panel is a rectangle with two round ends."""
    f, g = font("bold", 23), font("sans", 17)
    w, h = round(max(f.getlength(title), g.getlength(note))) + 60, 58
    canvas = Canvas(w, h, PANEL)
    icon(canvas.c, kind, 0, 11, 36, ORANGE)
    image = canvas.image()
    draw = ImageDraw.Draw(image)
    draw.text((56, 0), title, font=f, fill=rgb(CREAM))
    draw.text((56, 34), note, font=g, fill=rgb(MUTED))
    save(name, image)


def row_ends():
    for name, side in (("row-left", "l"), ("row-right", "r")):
        canvas = Canvas(20, 88)
        canvas.set(PANEL)
        rounded(canvas.c, 0, 0, 20, 88, 20, side)
        canvas.c.fill()
        save(name, canvas.image())


def step(name, title, source):
    """One tool call of Spark: what it does and where the data comes from."""
    w, h = 340, 34
    image = Image.new("RGB", (w, h), rgb(BG))
    draw = ImageDraw.Draw(image)
    draw.text((0, 4), title, font=font("sans", 19), fill=rgb(CREAM))
    f = font("sans", 15)
    draw.text((w - f.getlength(source), 8), source, font=f, fill=rgb(MUTED))
    save(name, image)


def small(name, kind, size, color, bg=BG, extra=False):
    canvas = Canvas(size, size, bg)
    icon(canvas.c, kind, 0, 0, size, color, extra=extra)
    save(name, canvas.image())


def pill(name, label, kind, color):
    f = font("sans", 15)
    w = round(f.getlength(label)) + (50 if kind else 28)
    canvas = Canvas(w, 32)
    canvas.set(PANEL)
    rounded(canvas.c, 0, 0, w, 32, 16)
    canvas.c.fill()
    if kind:
        icon(canvas.c, kind, 13, 7, 18, color, 2.2)
    image = canvas.image()
    ImageDraw.Draw(image).text((38 if kind else 14, 6), label, font=f, fill=rgb(color))
    save(name, image)


def coils():
    for name, label, color in (("coil", "", PANEL), ("coil-bad", "", "#6a2f1e")):
        canvas = Canvas(64, 84)
        c = canvas.c
        canvas.set(color)
        rounded(c, 4, 0, 56, 34, 8)
        c.fill()
        rounded(c, 20, 30, 24, 54, 6)
        c.fill()
        canvas.set(ORANGE if "bad" in name else MUTED)
        c.set_line_width(2)
        for y in (42, 50, 58, 66):
            c.move_to(22, y)
            c.line_to(42, y - 3)
            c.stroke()
        save(name, canvas.image())
    for n in range(1, 5):
        text(f"cyl{n}", str(n), "sans", 18, MUTED)


ring()
eyes()
avatar("avatar")
avatar("avatar-happy", True)
text("mark", "Spark", "mark", 34)
pill("demo", "макет", None, MUTED)
pill("mic-on", "Микрофон", "mic", MINT)
small("wifi", "wifi", 26, CREAM)
small("wifi-off", "wifi", 26, MUTED, extra=True)
small("gear", "gear", 28, CREAM)
save("strip", Image.new("RGB", (480, 40), rgb(BG)))
tab("tab-camera", "camera", "left", True)
tab("tab-none", "plus", "right", False, True)
tab("tab-obd", "car", "right", True)
tab("tab-meter", "meter", "right", True)
tab("tab-uart", "chip", "right", True)

# status.c draws here.
save("status-power", Image.new("RGB", (90, 26), rgb(BG)))
save("status-traffic", Image.new("RGB", (130, 24), rgb(BG)))

# The voice of Spark on the main page.
for name, value in {
        "say-hello": "Что разберём?",
        "say-obd": "Чувствую машину.\nЧто с ней?",
        "say-meter": "Щупы у меня.\nКуда ткнём?",
        "say-uart": "Кто-то бормочет в порт.\nПослушаем?",
        "say-need": "Верю на слово, но хочу\nпощупать. Подключи OBD-II.",
        "say-done": "Записал. В следующий раз\nугадаю быстрее.",
        "say-off": "Отпустил. Справа\nснова пусто.",
        "say-photo": "Запомнил кадр.\nСпроси меня о нём.",
        "say-deaf": "Ты это выключил.\nВключается в настройках."}.items():
    text(name, value, "serif", 29, align="center")
button("talk", 268, 70, "Говорить", "mic")
button("stop", 268, 70, "Это всё", "check", PANEL, CREAM)
button("cancel", 268, 58, "Отмена", None, PANEL, CREAM, 20)

# Listening.
text("listen", "Слушаю", "serif", 29)
f = "«Мотор троит", "на холостых.", "Что проверить?»"
for index, value in enumerate(f):
    text(f"word{index}", value, "sans", 24, CREAM)

# Work with the tools.
text("think", "Сейчас разберусь", "serif", 27)
text("think-again", "Проверяю догадку", "serif", 27)
step("step0", "Читаю коды", "OBD-II")
step("step1", "Пропуски по цилиндрам", "OBD-II")
step("step2", "Ищу похожее в базе", "Worktree")
step("again0", "Считаю пропуски заново", "OBD-II")
step("again1", "Сверяю с замером", "Worktree")
small("step-done", "check", 24, MINT)
canvas = Canvas(24, 24)
canvas.set(ORANGE)
canvas.c.arc(12, 12, 5, 0, 7)
canvas.c.fill()
save("step-now", canvas.image())

# The finding.
text("code303", "P0303", "bold", 50, ORANGE)
text("code303-note", "Пропуски зажигания, цилиндр 3", "sans", 19, MUTED)
text("finding", "Код называет симптом.\nЯ подозреваю катушку:\nтак было в 3 случаях из 5.", "serif", 27)
text("source", "Worktree · Гараж · 5 случаев", "sans", 17, MUTED)
small("book", "book", 24, MUTED)
button("show-coil", 344, 70, "Показать катушку", "camera")
button("live", 70, 70, "", "pulse", PANEL, CREAM)

# Live data.
text("live-title", "Живые данные", "bold", 24)
text("rpm-unit", "об/мин", "sans", 20, MUTED)
for digit in range(10):
    f = font("bold", 66)
    image = Image.new("RGB", (44, 54), rgb(BG))
    box = f.getbbox(str(digit))
    top = f.getbbox("0")
    ImageDraw.Draw(image).text(((44 - box[2] - box[0]) / 2, -top[1] + 1), str(digit), font=f, fill=rgb(CREAM))
    save(f"digit{digit}", image)
text("live-temp", "Антифриз 86 °C", "sans", 18, MUTED)
text("live-volt", "Сеть 14,1 В", "sans", 18, MUTED)
text("live-miss", "Рабочие такты по цилиндрам", "sans", 18, MUTED)
button("close", 58, 58, "", "close", PANEL, CREAM)
button("back", 268, 60, "Назад к выводу", None, PANEL, CREAM, 20)

# The camera.
text("aim-coil", "Наведи на катушку 3", "bold", 22)
text("aim-any", "Показывай", "bold", 22)
text("camera-wait", "Открываю глаз", "serif", 24, MUTED)
text("camera-none", "Не вижу камеру", "serif", 24, MUTED)
button("shot", 268, 66, "Снять кадр", "camera")
button("use", 268, 66, "Беру этот", "check")
button("retake", 126, 66, "Ещё раз", None, PANEL, CREAM, 19)
save("camera-slot", Image.new("RGB", (288, 288), rgb(BG)))

# The test.
text("swap-title", "Поменяй местами\nкатушки 2 и 3", "serif", 29)
text("swap-note", "Зажигание выключено. Если пропуски\nуйдут за катушкой, виновата она.", "sans", 19, MUTED, gap=1.35)
coils()
button("swapped", 300, 70, "Поменял, заводи")

# The proof.
text("code302", "P0302", "bold", 50, ORANGE)
text("code302-note", "Пропуски перешли на цилиндр 2", "sans", 19, MUTED)
text("proof", "Ушли за катушкой.\nЗначит, меняем её.", "serif", 29)
text("rule", "Читаю сам. Меняю в машине\nтолько с твоего разрешения.", "sans", 18, MUTED, gap=1.35)
button("erase", 330, 66, "Удерживай: стереть коды", None, PANEL, CREAM, 20)
text("later", "Не сейчас", "sans", 18, MUTED)
pill("saved", "Worktree · Гараж · случай 6", "book", MINT)

# The choice of a module.
text("pick-title", "Что подключаем?", "serif", 30)
text("pick-note", "Правый разъём. Модуль представится сам,\nв макете выбери его касанием.", "sans", 16, MUTED, gap=1.35)
row_ends()
row("row-obd", "car", "OBD-II", "Машина: коды, обороты, датчики")
row("row-meter", "meter", "Мультиметр", "Напряжение, ток, прозвонка")
row("row-uart", "chip", "UART и I²C", "Платы: журналы, адреса, датчики")
button("unplug", 268, 54, "Отключить модуль", None, PANEL, CREAM, 19)


# The settings draw their own text: names of networks are not known here. The
# fonts and icons are masks in a second scene, Kit.qml.
KIT = HERE / "kit"
KIT.mkdir(exist_ok=True)
ASCII = "".join(map(chr, range(0x20, 0x7f)))
RUSSIAN = "".join(map(chr, range(0x410, 0x450))) + "Ёё«»„“”‘’—–·…№°•±≈×→€₽"
source = (HERE / "settings.c").read_text()
titles = "".join(re.findall(r'TITLE\("([^"]*)"\)', source))
header = ["/* Written by make-art.py. */", "struct glyph { uint16_t code, x, y; uint8_t width; int8_t left; uint8_t advance; };"]


def mask(name, image):
    image.convert("RGB").save(KIT / f"{name}.png")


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
ICONS = ("back", "next", "wifi", "lock", "eye", "eye-off", "mic", "camera", "book", "shield", "sun", "speaker",
         "battery", "mind", "erase", "shift", "check", "close")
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
unused = sizes.keys() - used
print("pixels", sum(w * h for n, (w, h) in sizes.items() if n in used), "unused", sorted(unused))
