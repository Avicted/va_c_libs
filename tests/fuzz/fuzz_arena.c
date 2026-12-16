// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The input is a program for the arena: allocations (plain, aligned, realloc, strings), temp scopes,
 * pop_to and reset, on a fixed and on a reserved arena. Under ASan every write must stay inside its
 * allocation, and the bookkeeping invariants must hold after every step. */
#include "fuzz.h"

#include <stdio.h>

enum
{
	MAX_TEMPS = 4
};

static void
run(va_arena_t *a, const uint8_t *data, size_t size)
{
	va_arena_temp_t temps[MAX_TEMPS];
	size_t depth = 0;
	uint8_t *last = NULL; /* the live, most recent allocation (for realloc) */
	size_t last_size = 0;

	for (size_t i = 0; i + 1 < size; i += 2)
	{
		const unsigned op = data[i] % 8;
		const unsigned arg = data[i + 1];
		switch (op)
		{
		case 0: /* plain allocation, default alignment */
		{
			size_t n = (size_t)arg * 4;
			uint8_t *p = (uint8_t *)va_arena_alloc(a, n);
			if (p)
			{
				CHECK(((uintptr_t)p & (VA_ARENA__DEFAULT_ALIGNMENT - 1)) == 0);
				memset(p, 0xAB, n);
				last = p;
				last_size = n;
			}
			break;
		}
		case 1: /* aligned allocation */
		{
			size_t align = (size_t)1 << (arg % 7);
			uint8_t *p = (uint8_t *)va_arena_alloc_aligned(a, arg, align);
			if (p)
			{
				CHECK(((uintptr_t)p & (align - 1)) == 0);
				memset(p, 0xAB, arg);
				last = p;
				last_size = arg;
			}
			break;
		}
		case 2: /* realloc the last allocation: the old bytes survive */
		{
			if (last)
			{
				size_t n = (size_t)arg * 8;
				uint8_t *p = (uint8_t *)va_arena_realloc(a, last, last_size, n);
				if (p)
				{
					size_t keep = last_size < n ? last_size : n;
					for (size_t k = 0; k < keep; k++)
					{
						CHECK(p[k] == 0xAB);
					}
					memset(p, 0xAB, n);
					last = p;
					last_size = n;
				}
			}
			break;
		}
		case 3: /* open a temp scope */
			if (depth < MAX_TEMPS)
			{
				temps[depth++] = va_arena_temp_begin(a);
			}
			break;
		case 4: /* close the newest temp scope */
			if (depth > 0)
			{
				va_arena_temp_end(temps[--depth]);
				last = NULL;
			}
			break;
		case 5: /* pop to a position at or below the current one */
			va_arena_pop_to(a, va_arena_pos(a) / 255 * arg);
			depth = 0; /* positions of open scopes may now be above the top: forget them */
			last = NULL;
			break;
		case 6:
			if (arg % 8 == 0)
			{
				CHECK(va_arena_reset(a) == 0);
				depth = 0;
				last = NULL;
			}
			break;
		default: /* strings */
		{
			char text[16];
			snprintf(text, sizeof(text), "%u", arg);
			char *s = va_arena_printf(a, "%u", arg);
			if (s)
			{
				CHECK(strcmp(s, text) == 0);
			}
			char *d = va_arena_strndup(a, text, arg % 4);
			if (d)
			{
				CHECK(strlen(d) <= 3 && strncmp(d, text, strlen(d)) == 0);
			}
			last = NULL;
			break;
		}
		}
		CHECK(va_arena_used_size(a) <= va_arena_total_size(a));
	}
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	va_arena_t *fixed = va_arena_create(4096);
	CHECK(fixed != NULL);
	run(fixed, data, size);
	va_arena_destroy(&fixed);

	va_arena_t *reserved = va_arena_create_reserve((size_t)1 << 20, 4096);
	CHECK(reserved != NULL);
	run(reserved, data, size);
	va_arena_destroy(&reserved);
	return 0;
}
