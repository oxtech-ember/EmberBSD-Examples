/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_LANG_H
#define MOSAICO_SPARK_LANG_H

/* make-lang.py writes this from the files in lang/. */
#include "mosaico-spark-texts.h"

/* One of enum lang. The settings file keeps this number. */
extern int lang_now;

/* The text NAME of lang/ in the language of the user. */
#define T(name) lang_text(TEXT_##name)
const char *lang_text(enum text);
const char *lang_in(int lang, enum text);
/* The ISO 639 code, for example "ru". */
const char *lang_code(void);

#endif
