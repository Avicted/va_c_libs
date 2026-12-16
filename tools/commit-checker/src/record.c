// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "record.h"

#include "va_string.h"

#include <limits.h>
#include <string.h>

int
read_line(FILE *fp, char *buf, size_t size)
{
	/* fgets counts in int. Every caller passes a small fixed buffer, so the
	 * clamp never bites; it is here so the narrowing conversion is explicit and
	 * bounded rather than left to the caller to get right. */
	if (size == 0 || size > (size_t)INT_MAX)
	{
		return 0;
	}

	if (!fgets(buf, (int)size, fp))
	{
		return 0;
	}

	size_t len = strcspn(buf, "\r\n");
	if (buf[len] == '\0') /* no newline seen: the line was truncated */
	{
		int c;
		while ((c = fgetc(fp)) != '\n' && c != EOF)
		{
		}
	}
	buf[len] = '\0';
	return 1;
}

int
parse_plain_record(char *line, struct commit *c)
{
	/* git emits a trailing space even for an empty subject, so a line without
	 * one is unparseable rather than merely empty. */
	long space = va_str_index_of_char(va_str_from(line), ' ');
	if (space < 0)
	{
		return 0;
	}

	line[space] = '\0';
	c->hash = line;
	c->subject = line + space + 1;
	return 1;
}

int
parse_author_record(char *line, struct commit *c)
{
	size_t tabs[AUTHOR_FIELDS - 1];
	va_str_t rest = va_str_from(line);
	size_t base = 0;

	for (int i = 0; i < AUTHOR_FIELDS - 1; i++)
	{
		long at = va_str_index_of_char(rest, '\t');
		if (at < 0)
		{
			return 0;
		}
		tabs[i] = base + (size_t)at;
		base = tabs[i] + 1;
		rest = va_str_slice(rest, (size_t)at + 1, rest.len);
	}

	/* Only split once every separator is known to be there, so a short record
	 * leaves `line` intact for the caller to report verbatim. */
	for (int i = 0; i < AUTHOR_FIELDS - 1; i++)
	{
		line[tabs[i]] = '\0';
	}

	c->hash = line;
	c->name = line + tabs[0] + 1;
	c->email = line + tabs[1] + 1;
	c->sig = line + tabs[2] + 1;
	c->subject = line + tabs[3] + 1;
	return 1;
}
