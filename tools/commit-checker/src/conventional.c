// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "conventional.h"

#include "va_string.h"

#include <ctype.h>

static const char *TYPES[] = {"feat", "fix",   "docs", "style", "refactor", "perf",
							  "test", "build", "ci",   "chore", "revert",	NULL};

/* Subjects git generates itself. Rejecting these would break merges and
 * `git commit --fixup` / `--squash` autosquash workflows. */
static const char *PASSTHROUGH[] = {"Merge ", "fixup! ", "squash! ", NULL};

const char **
conventional_types(void)
{
	return TYPES;
}

/* Returns 1 if `type` is a known conventional-commit type. */
static int
is_valid_type(va_str_t type)
{
	for (int i = 0; TYPES[i] != NULL; i++)
	{
		if (va_str_eq(type, va_str_from(TYPES[i])))
		{
			return 1;
		}
	}
	return 0;
}

int
is_conventional(const char *msg)
{
	va_str_t s = va_str_from(msg);

	for (int i = 0; PASSTHROUGH[i] != NULL; i++)
	{
		if (va_str_starts_with(s, va_str_from(PASSTHROUGH[i])))
		{
			return 1;
		}
	}

	size_t idx = 0;
	while (idx < s.len && isalpha((unsigned char)s.data[idx]))
	{
		idx++;
	}

	if (idx == 0 || !is_valid_type(va_str_slice(s, 0, idx)))
	{
		return 0;
	}

	va_str_t rest = va_str_slice(s, idx, s.len);

	if (va_str_starts_with(rest, VA_STR_LIT("(")))
	{
		long close = va_str_index_of_char(rest, ')');
		if (close < 0 || close == 1) /* unterminated, or an empty scope */
		{
			return 0;
		}
		rest = va_str_slice(rest, (size_t)close + 1, rest.len);
	}

	rest = va_str_strip_prefix(rest, VA_STR_LIT("!"));

	if (!va_str_starts_with(rest, VA_STR_LIT(": ")))
	{
		return 0;
	}
	rest = va_str_slice(rest, 2, rest.len);

	return rest.len > 0 && rest.data[0] != '\n';
}
