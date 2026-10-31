// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef TESTS_CAPTURE_H
#define TESTS_CAPTURE_H

/* Redirects stdout and stderr into temp files so a test can assert on what a
 * function printed. The two streams are captured separately: which stream a
 * message goes to is itself part of the contract (verdicts on stdout,
 * diagnostics on stderr, so either can be redirected on its own).
 *
 * Never assert between capture_begin and capture_end: a failing cmocka
 * assertion longjmps out and the descriptors would stay redirected for the
 * rest of the run, swallowing every later message. Capture, restore, then
 * assert. */

#include <stdio.h>
#include <string.h>
#include <unistd.h>

struct capture
{
	int saved_out;
	int saved_err;
	FILE *out;
	FILE *err;
};

static inline void
capture_begin(struct capture *c)
{
	fflush(stdout);
	fflush(stderr);
	c->out = tmpfile();
	c->err = tmpfile();
	c->saved_out = dup(STDOUT_FILENO);
	c->saved_err = dup(STDERR_FILENO);
	if (c->out != NULL)
	{
		dup2(fileno(c->out), STDOUT_FILENO);
	}
	if (c->err != NULL)
	{
		dup2(fileno(c->err), STDERR_FILENO);
	}
}

static inline void
capture_read(FILE *fp, char *buf, size_t size)
{
	buf[0] = '\0';
	if (fp == NULL)
	{
		return;
	}
	rewind(fp);
	size_t n = fread(buf, 1, size - 1, fp);
	buf[n] = '\0';
	fclose(fp);
}

static inline void
capture_end(struct capture *c, char *out_buf, size_t out_size, char *err_buf, size_t err_size)
{
	fflush(stdout);
	fflush(stderr);
	dup2(c->saved_out, STDOUT_FILENO);
	dup2(c->saved_err, STDERR_FILENO);
	close(c->saved_out);
	close(c->saved_err);
	capture_read(c->out, out_buf, out_size);
	capture_read(c->err, err_buf, err_size);
}

/* A stream holding `text`, positioned at the start: the stdin substitute for
 * the functions that read a record stream. */
static inline FILE *
stream_of(const char *text)
{
	FILE *fp = tmpfile();
	if (fp == NULL)
	{
		return NULL;
	}
	fputs(text, fp);
	rewind(fp);
	return fp;
}

/* Number of times `needle` occurs in `haystack`. Used where the count is the
 * assertion, e.g. a truncated line must yield exactly one diagnostic. */
static inline int
count_occurrences(const char *haystack, const char *needle)
{
	int n = 0;
	size_t len = strlen(needle);
	for (const char *p = haystack; (p = strstr(p, needle)) != NULL; p += len)
	{
		n++;
	}
	return n;
}

#endif /* TESTS_CAPTURE_H */
