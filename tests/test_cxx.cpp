// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Compiled as C++ by `make test-cxx`: the headers and their implementations must build and work
 * when a C++ translation unit (a game engine, say) includes them. */
#include <cstdio>
#include <cstring>

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STRING_IMPLEMENTATION
#include "va_string.h"

int
main()
{
	arena_t *arena = arena_create(1024);
	if (arena == nullptr)
	{
		return 1;
	}
	char *p = arena_strdup(arena, "arena");
	int ok = p != nullptr && std::strcmp(p, "arena") == 0;
	arena_destroy(&arena);

	va_builder_t b = va_builder();
	ok = ok && va_append(&b, VA_LIT("  va_string  ")) && va_eq(va_trim(va_view(&b)), VA_LIT("va_string"));
	va_builder_free(&b);

	std::puts(ok ? "test_cxx passed" : "test_cxx FAILED");
	return ok ? 0 : 1;
}
