// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "report.h"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define RED	   "\033[31m"
#define GREEN  "\033[32m"
#define YELLOW "\033[33m"
#define RESET  "\033[0m"

#define C(on, code) ((on) ? (code) : "")

static int color_out;
static int color_err;

static int
want_color(int fd)
{
	return getenv("NO_COLOR") == NULL && isatty(fd);
}

void
report_init(void)
{
	color_out = want_color(STDOUT_FILENO);
	color_err = want_color(STDERR_FILENO);
}

void
report_set_colors(int out, int err)
{
	color_out = out;
	color_err = err;
}

/* The one place a tagged line is assembled: the tag and its colour, then the
 * caller's message. */
static void
emit(FILE *fp, int color, const char *code, const char *tag, const char *fmt, va_list ap)
{
	fprintf(fp, "%s[%s]%s ", C(color, code), tag, C(color, RESET));
	vfprintf(fp, fmt, ap);
}

void
report_ok(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	emit(stdout, color_out, GREEN, "OK", fmt, ap);
	va_end(ap);
}

void
report_error(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	emit(stderr, color_err, RED, "ERROR", fmt, ap);
	va_end(ap);
}

void
report_warn(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	emit(stderr, color_err, YELLOW, "WARN", fmt, ap);
	va_end(ap);
}
