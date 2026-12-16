// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

// A vector whose storage lives in an arena: growing it never copies (it is the arena's most
// recent allocation) and there is nothing to free per vector.
#define VA_VEC_ARENA
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"

#include <stdio.h>

typedef VA_VEC_T(int) int_vec_t;

int
main(void)
{
	va_arena_t *arena = va_arena_create_reserve((size_t)64 * 1024 * 1024, 0);
	if (arena == NULL)
	{
		return 1;
	}

	int_vec_t squares = VA_VEC_INIT;
	VA_VEC_USE_ARENA(&squares, arena);

	for (int i = 0; i < 100000; i++)
	{
		if (!VA_VEC_PUSH(&squares, i * i % 1000))
		{
			fprintf(stderr, "arena full\n");
			va_arena_destroy(&arena);
			return 1;
		}
	}
	printf("%zu elements, arena used %zu bytes\n", squares.len, va_arena_used_size(arena));

	// One call frees every vector that lives in the arena.
	va_arena_destroy(&arena);
	return 0;
}
