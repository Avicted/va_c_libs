// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

// A map whose storage lives in an arena. Growth leaves the old table behind in the arena, so
// reserve() the expected size first: the map then never reallocates.
#define VA_MAP_ARENA
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_MAP_IMPLEMENTATION
#include "va_map.h"

#include <stdint.h>
#include <stdio.h>

int
main(void)
{
	va_arena_t *arena = va_arena_create_reserve((size_t)64 * 1024 * 1024, 0);
	if (arena == NULL)
	{
		return 1;
	}

	va_map_t squares;
	va_map_init(&squares, sizeof(uint32_t), sizeof(uint64_t), NULL, NULL);
	va_map_use_arena(&squares, arena);
	if (!va_map_reserve(&squares, 10000))
	{
		va_arena_destroy(&arena);
		return 1;
	}

	for (uint32_t i = 0; i < 10000; i++)
	{
		uint64_t sq = (uint64_t)i * i;
		if (!va_map_put(&squares, &i, &sq))
		{
			va_arena_destroy(&arena);
			return 1;
		}
	}
	printf("%zu entries, arena used %zu bytes\n", squares.len, va_arena_used_size(arena));

	// No va_map_free needed: destroying the arena releases everything.
	va_arena_destroy(&arena);
	return 0;
}
