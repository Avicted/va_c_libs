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

#define VA_STR_IMPLEMENTATION
#include "va_string.h"

int
main(void)
{
	va_arena_t *arena = va_arena_create(1024);
	if (arena == NULL)
	{
		return 1;
	}
	char *p = va_arena_strdup(arena, "arena");
	int ok = p != NULL && strcmp(p, "arena") == 0;
	va_arena_destroy(&arena);

	va_str_builder_t b = va_str_builder();
	ok = ok && va_str_append(&b, VA_STR_LIT("  va_string  ")) &&
		 va_str_eq(va_str_trim(va_str_view(&b)), VA_STR_LIT("va_string"));
	va_str_builder_free(&b);

	puts(ok ? "test_stds passed" : "test_stds FAILED");
	return ok ? 0 : 1;
}
