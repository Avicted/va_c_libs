// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The embedded configuration, built by `make test-embedded`: no virtual memory (VA_ARENA_NO_VM) and
 * an arena whose storage comes from a static pool instead of malloc, the way a bare-metal target
 * sets it up. Natively (also -m32) it runs; for ARM it is compiled and linked only. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define POOL_SIZE 16384

static _Alignas(16) uint8_t pool[POOL_SIZE];
static size_t pool_used;

static void *
pool_alloc(size_t n)
{
	size_t start = (pool_used + 15) & ~(size_t)15;
	if (n > POOL_SIZE || start > POOL_SIZE - n)
	{
		return NULL;
	}
	pool_used = start + n;
	return pool + start;
}

static void
pool_free(void *p)
{
	(void)p; /* the pool is rewound as a whole */
}

static void *
pool_realloc(void *p, size_t n)
{
	(void)p;
	return pool_alloc(n); /* va_arena_create never reallocates; shown for completeness */
}

#define VA_ARENA_NO_VM
#define VA_ARENA_MALLOC(sz)		pool_alloc(sz)
#define VA_ARENA_REALLOC(p, sz) pool_realloc(p, sz)
#define VA_ARENA_FREE(p)		pool_free(p)
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define CHECK(cond)                                                                                                    \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(cond))                                                                                                   \
		{                                                                                                              \
			fprintf(stderr, "embedded_smoke: failed: %s\n", #cond);                                                    \
			return 1;                                                                                                  \
		}                                                                                                              \
	} while (0)

int
main(void)
{
	/* no VM: reserved arenas are unavailable and say so by returning NULL */
	CHECK(va_arena_create_reserve(1024 * 1024, 0) == NULL);

	va_arena_t *a = va_arena_create(4096);
	CHECK(a != NULL);

	uint32_t *n = (uint32_t *)va_arena_alloc(a, sizeof(*n));
	CHECK(n != NULL && ((uintptr_t)n & (VA_ARENA__DEFAULT_ALIGNMENT - 1)) == 0);
	*n = 0xC0FFEEu;

	char *s = va_arena_strdup(a, "cortex");
	CHECK(s != NULL && strcmp(s, "cortex") == 0);
	char *f = va_arena_printf(a, "%d-%s", 42, "m4");
	CHECK(f != NULL && strcmp(f, "42-m4") == 0);

	/* temp scopes rewind, and the freed space is reused */
	va_arena_temp_t t = va_arena_temp_begin(a);
	void *scratch = va_arena_alloc(a, 1000);
	CHECK(scratch != NULL);
	va_arena_temp_end(t);
	CHECK(va_arena_alloc(a, 1000) == scratch);

	/* a fixed arena does not grow: exhaustion is an error return, not a crash */
	CHECK(va_arena_alloc(a, 1u << 20) == NULL);
	va_arena_reset(a);
	CHECK(va_arena_used_size(a) == 0 && *n == 0xC0FFEEu);

	va_arena_destroy(&a);
	CHECK(a == NULL);

	/* the pool itself running dry is reported too */
	CHECK(va_arena_create(POOL_SIZE) == NULL);

	puts("embedded_smoke passed");
	return 0;
}
