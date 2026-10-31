// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Arena-backed builders: with VA_STRING_ARENA, va_builder_arena puts the builder's storage in an
 * arena_t. Growth happens in place while the builder is the arena's newest allocation, and
 * va_builder_free is a no-op: arena_reset (or arena_destroy) releases everything at once.
 * That makes a per-iteration scratch arena a cheap home for formatted text. */
#include <stdio.h>

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STRING_ARENA
#define VA_STRING_IMPLEMENTATION
#include "va_string.h"

#define FRAMES 3

int
main(void)
{
	arena_t *scratch = arena_create(64 * 1024);
	if (!scratch)
	{
		fprintf(stderr, "Failed to create arena\n");
		return 1;
	}

	for (int frame = 0; frame < FRAMES; frame++)
	{
		va_builder_t line = va_builder_arena(scratch, 16);
		bool ok = line.data != NULL && va_appendf(&line, "frame %d:", frame);
		for (int i = 0; ok && i < 5; i++)
		{
			ok = va_appendf(&line, " %d", frame * 10 + i);
		}
		if (!ok)
		{
			fprintf(stderr, "scratch arena is too small\n");
			arena_destroy(&scratch);
			return 1;
		}

		printf("%s (arena used: %zu bytes)\n", va_cstr(&line), arena_used_size(scratch));

		va_builder_free(&line); /* a no-op here: the arena owns the memory */
		arena_reset(scratch);	/* O(1): the next frame reuses the same bytes */
	}

	printf("after the loop the arena holds %zu bytes\n", arena_used_size(scratch));
	arena_destroy(&scratch);
	return 0;
}
