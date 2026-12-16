// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <stdio.h>

#define VA_BITS_ARENA
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"

// A prime sieve over a bitset (a set bit means "composite"), with its storage in an arena.
int
main(void)
{
	enum
	{
		LIMIT = 100
	};
	va_arena_t *arena = va_arena_create(4096);
	if (arena == NULL)
	{
		return 1;
	}
	va_bits_set_t composite;
	va_bits_set_init(&composite);
	va_bits_set_use_arena(&composite, arena);
	if (!va_bits_set_resize(&composite, LIMIT + 1))
	{
		va_arena_destroy(&arena);
		return 1;
	}
	for (size_t i = 2; i * i <= LIMIT; i++)
	{
		if (!va_bits_set_get(&composite, i))
		{
			for (size_t j = i * i; j <= LIMIT; j += i)
			{
				va_bits_set_put(&composite, j);
			}
		}
	}

	// Flip the set so that the primes are the set bits, then walk them.
	for (size_t i = 0; i <= LIMIT; i++)
	{
		va_bits_set_flip(&composite, i);
	}
	va_bits_set_unset(&composite, 0);
	va_bits_set_unset(&composite, 1);
	printf("primes up to %d (%zu):", LIMIT, va_bits_set_count(&composite));
	for (size_t i = 0; va_bits_set_next(&composite, i, &i); i++)
	{
		printf(" %zu", i);
	}
	printf("\n");
	const size_t count = va_bits_set_count(&composite);
	va_bits_set_free(&composite);
	va_arena_destroy(&arena);
	return count != 25;
}
