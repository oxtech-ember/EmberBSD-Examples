/* SPDX-License-Identifier: BSD-2-Clause */
/* Copyright (c) 2026 EmberBSD contributors. */

#include "lang.h"

int lang_now;

const char *
lang_in(int lang, enum text text)
{
	return lang_texts[lang][text];
}

const char *
lang_text(enum text text)
{
	return lang_in(lang_now, text);
}

const char *
lang_code(void)
{
	return lang_codes[lang_now];
}
