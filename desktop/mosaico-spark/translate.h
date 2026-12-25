/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#ifndef MOSAICO_SPARK_TRANSLATE_H
#define MOSAICO_SPARK_TRANSLATE_H

#include "eqml.h"

/* lupdate of Qt finds the texts of these names: translate(context, text) and
 * translate(context, text, "how the program uses it"). */
#define translate(...) TRANSLATE_(__VA_ARGS__, NULL, NULL)
#define TRANSLATE_(context, text, disambiguation, ...) \
	eqml_translate(context, text, disambiguation)
/* For a table: the program translates the text when it shows it. */
#define QT_TRANSLATE_NOOP(context, text) text

#endif
