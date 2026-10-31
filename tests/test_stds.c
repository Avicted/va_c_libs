// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Compiled under -std=c99/c11/c17/c23 by `make test-stds`: both headers must build and work
 * with every standard the core API supports (the aligned arena helpers need C11). */
#include <stdio.h>
#include <string.h>

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STRING_IMPLEMENTATION
#include "va_string.h"

int
main(void)
{
	arena_t *arena = arena_create(1024);
	if (arena == NULL)
	{
		return 1;
	}
	char *p = arena_strdup(arena, "arena");
	int ok = p != NULL && strcmp(p, "arena") == 0;
	arena_destroy(&arena);

	va_builder_t b = va_builder();
	ok = ok && va_append(&b, VA_LIT("  va_string  ")) && va_eq(va_trim(va_view(&b)), VA_LIT("va_string"));
	va_builder_free(&b);

	puts(ok ? "test_stds passed" : "test_stds FAILED");
	return ok ? 0 : 1;
}
