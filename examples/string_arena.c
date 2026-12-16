// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Arena-backed builders: with VA_STR_ARENA, va_str_builder_arena puts the builder's storage in an
 * va_arena_t. Growth happens in place while the builder is the arena's newest allocation, and
 * va_str_builder_free is a no-op: va_arena_reset (or va_arena_destroy) releases everything at once.
 * That makes a per-iteration scratch arena a cheap home for formatted text. */
#include <stdio.h>

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STR_ARENA
#define VA_STR_IMPLEMENTATION
#include "va_string.h"

#define FRAMES 3

int
main(void)
{
	va_arena_t *scratch = va_arena_create(64 * 1024);
	if (!scratch)
	{
		fprintf(stderr, "Failed to create arena\n");
		return 1;
	}

	for (int frame = 0; frame < FRAMES; frame++)
	{
		va_str_builder_t line = va_str_builder_arena(scratch, 16);
		bool ok = line.data != NULL && va_str_appendf(&line, "frame %d:", frame);
		for (int i = 0; ok && i < 5; i++)
		{
			ok = va_str_appendf(&line, " %d", frame * 10 + i);
		}
		if (!ok)
		{
			fprintf(stderr, "scratch arena is too small\n");
			va_arena_destroy(&scratch);
			return 1;
		}

		printf("%s (arena used: %zu bytes)\n", va_str_cstr(&line), va_arena_used_size(scratch));

		va_str_builder_free(&line); /* a no-op here: the arena owns the memory */
		va_arena_reset(scratch);	/* O(1): the next frame reuses the same bytes */
	}

	printf("after the loop the arena holds %zu bytes\n", va_arena_used_size(scratch));
	va_arena_destroy(&scratch);
	return 0;
}
