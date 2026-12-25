#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.
"""Make C tables from the texts in lang/, and check them.

usage: make-lang.py OUT.c OUT.h
"""
from pathlib import Path
import re
import sys

HERE = Path(__file__).resolve().parent
# The settings file and spark.c use this order. Add new languages at the end.
LANGUAGES = "ru", "en", "zh"


def read(code):
    """Return the texts of a language: each line is NAME = text."""
    texts = {}
    for number, line in enumerate((HERE / "lang" / f"{code}.txt").read_text("utf-8").splitlines(), 1):
        if not line.strip() or line.startswith("#"):
            continue
        name, equal, text = line.partition("=")
        name, text = name.strip(), text.strip()
        where = f"lang/{code}.txt:{number}"
        if not equal or not re.fullmatch("[A-Z][A-Z0-9_]*", name) or not text:
            sys.exit(f"{where}: expected NAME = text")
        if name in texts:
            sys.exit(f"{where}: {name} is there two times")
        # Quotes keep the spaces at the ends.
        if len(text) > 1 and text[0] == text[-1] == '"':
            text = text[1:-1]
        texts[name] = text.replace("\\n", "\n")
    return texts


def formats(text):
    return re.findall(r"%[-0-9.]*l?[a-z%]", text)


def check(tables, kit):
    """Each language has the same names, the same values, and its letters."""
    first = tables[LANGUAGES[0]]
    for code, texts in tables.items():
        for name in first.keys() ^ texts.keys():
            sys.exit(f"lang/{code}.txt: {name} is not in all languages")
        for name, text in texts.items():
            if formats(text) != formats(first[name]):
                sys.exit(f"lang/{code}.txt: {name} needs {formats(first[name])}")
            # Titles use the large font. Any other text can be bold.
            title = name.endswith("_TITLE")
            for letter in set(text) - {"\n"}:
                fonts = ("title",) if title else ("small", "bold")
                for font in fonts:
                    if ord(letter) not in kit[font]:
                        sys.exit(f"lang/{code}.txt: {name}: the {font} font has no {letter}: run make-art.py")


def kit_letters():
    header, letters = (HERE / "kit-data.h").read_text(), {}
    for font in "small", "bold", "title":
        body = re.search(rf"font_{font}\[\] = {{(.*?)}};", header, re.S)[1]
        letters[font] = {int(code) for code in re.findall(r"{ (\d+),", body)}
        count = int(re.search(rf"HAN_{font.upper()}_COUNT (\d+)", header)[1])
        data = (HERE / "kit" / f"han-{font}.bin").read_bytes()
        letters[font] |= {int.from_bytes(data[i:i + 2], "little") for i in range(0, 2 * count, 2)}
    return letters


def quote(text):
    for a, b in ("\\", "\\\\"), ('"', '\\"'), ("\n", "\\n"):
        text = text.replace(a, b)
    return f'"{text}"'


def main():
    tables = {code: read(code) for code in LANGUAGES}
    check(tables, kit_letters())
    names = list(tables[LANGUAGES[0]])
    note = "/* Written by make-lang.py from lang/. */\n"
    source = [note + '#include <stddef.h>\n\n#include "mosaico-spark-texts.h"\n',
              "const char *const lang_codes[LANG_COUNT] = { " + ", ".join(map(quote, LANGUAGES)) + " };",
              "const char *const lang_texts[LANG_COUNT][TEXT_COUNT] = {"]
    for code, texts in tables.items():
        source.append(f"\t[LANG_{code.upper()}] = {{")
        source += [f"\t\t[TEXT_{name}] = {quote(texts[name])}," for name in names]
        source.append("\t},")
    Path(sys.argv[1]).write_text("\n".join(source + ["};", ""]), "utf-8")
    header = [note + "#ifndef MOSAICO_SPARK_TEXTS_H\n#define MOSAICO_SPARK_TEXTS_H\n",
              "enum lang { " + ", ".join(f"LANG_{c.upper()}" for c in LANGUAGES) + ", LANG_COUNT };",
              "enum text {", "\tTEXT_NONE,"] + [f"\tTEXT_{name}," for name in names]
    header += ["\tTEXT_COUNT", "};", "extern const char *const lang_codes[LANG_COUNT];",
               "extern const char *const lang_texts[LANG_COUNT][TEXT_COUNT];", "", "#endif", ""]
    Path(sys.argv[2]).write_text("\n".join(header), "utf-8")


if __name__ == "__main__":
    main()
