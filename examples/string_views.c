// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* va_str_t views: non-owning (pointer, length) slices. Nothing here allocates; every function just
 * narrows or inspects the original text. This parses a small "key = value" config the way most
 * programs need to: split lines, trim, cut at '=', then convert the value. */
#include <stdio.h>

#define VA_STRING_IMPLEMENTATION
#include "va_string.h"

static const char CONFIG_TEXT[] = "# demo config\n"
								  "name   = racing demo\n"
								  "width  = 1280\n"
								  "height = 0x2D0\n"
								  "scale  = 1.5\n"
								  "vsync  = yes\n"
								  "\n"
								  "bogus line without equals\n";

int
main(void)
{
	va_str_t rest = va_str(CONFIG_TEXT);
	va_str_t line;
	int line_no = 0;
	int status = 0;

	while (va_split_next(&rest, '\n', &line))
	{
		line_no++;
		line = va_trim(line);
		if (line.len == 0 || va_starts_with(line, VA_LIT("#")))
		{
			continue; /* blank line or comment */
		}

		va_str_t key;
		va_str_t value;
		if (!va_cut(line, VA_LIT("="), &key, &value))
		{
			printf("line %d: no '=' in \"%.*s\", skipped\n", line_no, VA_FMT(line));
			continue;
		}
		key = va_trim(key);
		value = va_trim(value);

		long number;
		double real;
		bool flag;
		if (va_parse_long(value, 0, &number)) /* base 0: decimal, 0x.. hex, 0.. octal */
		{
			printf("%-8.*s integer %ld\n", VA_FMT(key), number);
		}
		else if (va_parse_double(value, &real))
		{
			printf("%-8.*s real    %.2f\n", VA_FMT(key), real);
		}
		else if (va_parse_bool(value, &flag))
		{
			printf("%-8.*s bool    %s\n", VA_FMT(key), flag ? "true" : "false");
		}
		else
		{
			printf("%-8.*s text    \"%.*s\"\n", VA_FMT(key), VA_FMT(value));
		}
	}

	/* Views compose: search, slice and compare without copying. */
	va_str_t path = VA_LIT("/assets/models/volvo_240.glb");
	long dot = va_last_index_of(path, VA_LIT("."));
	long slash = va_last_index_of(path, VA_LIT("/"));
	if (dot < 0 || slash < 0)
	{
		fprintf(stderr, "unexpected path\n");
		status = 1;
	}
	else
	{
		va_str_t stem = va_slice(path, (size_t)slash + 1, (size_t)dot);
		va_str_t ext = va_substr(path, (size_t)dot + 1, path.len);
		printf("\nstem=%.*s ext=%.*s is_glb=%s\n", VA_FMT(stem), VA_FMT(ext),
			   va_eq_ci(ext, VA_LIT("GLB")) ? "yes" : "no");
	}

	return status;
}
