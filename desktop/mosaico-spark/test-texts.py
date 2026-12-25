#!/usr/bin/env python3
# SPDX-License-Identifier: BSD-2-Clause
# Copyright (c) 2026 EmberBSD contributors.
"""Check on the host that the fonts have each letter of the texts in i18n/."""
from pathlib import Path
import re
import sys
from xml.etree import ElementTree

HERE = Path(__file__).resolve().parent
header = (HERE / "kit-data.h").read_text()
fonts = {name: {chr(int(code)) for code in re.findall(r"{ (\d+),", body)}
         for name, body in re.findall(r"font_(\w+)\[\] = {(.*?)};", header, re.S)}
errors = count = 0
for file in sorted((HERE / "i18n").glob("*.ts")):
    for message in ElementTree.parse(file).iter("message"):
        translation = message.find("translation")
        if translation.get("type") in ("obsolete", "vanished"):
            continue
        count += 1
        # Any other text than a title can be bold.
        title = message.findtext("comment") == "title"
        for text in message.findtext("source"), translation.text or "":
            for font in ("title", "bold") if title else ("small", "bold"):
                missing = set(text) - fonts[font] - {"\n"}
                if missing:
                    print(f"{file.name}: {text!r}: the {font} font has no {''.join(sorted(missing))}: run make-art.py")
                    errors += 1
print(f"{count} texts, {errors} errors")
sys.exit(errors != 0 or count == 0)
