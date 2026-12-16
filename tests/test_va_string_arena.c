// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* VA_STR_ARENA: a va_str_builder_t whose storage lives in a va_arena.h va_arena_t. */
#include <stdarg.h>
#include <stddef.h>

#include "va_test.h"
#include <stdint.h>
#include <string.h>

#include "va_arena.h"
#include "va_string.h"

static void
test_arena_builder_grows_in_place(va_test_t *t)
{
	va_arena_t *arena = va_arena_create(4096);
	VA_TEST_NOT_NULL(t, arena);

	va_str_builder_t b = va_str_builder_arena(arena, 8);
	VA_TEST_NOT_NULL(t, b.data);
	for (int i = 0; i < 200; i++)
	{
		VA_TEST_TRUE(t, va_str_append_cstr(&b, "0123456789"));
	}
	VA_TEST_INT_EQ(t, b.len, 2000);
	VA_TEST_INT_EQ(t, strlen(va_str_cstr(&b)), 2000);

	va_str_builder_free(&b); /* a no-op: the arena owns the memory */
	va_arena_destroy(&arena);
}

static void
test_arena_builder_survives_replace_all(va_test_t *t)
{
	va_arena_t *arena = va_arena_create(4096);
	VA_TEST_NOT_NULL(t, arena);

	va_str_builder_t b = va_str_builder_arena(arena, 0);
	VA_TEST_TRUE(t, va_str_append(&b, VA_STR_LIT("a-b-c")));
	VA_TEST_TRUE(t, va_str_replace_all(&b, VA_STR_LIT("-"), VA_STR_LIT("::")));
	VA_TEST_TRUE(t, va_str_eq(va_str_view(&b), VA_STR_LIT("a::b::c")));
	VA_TEST_TRUE(t, va_str_append_char(&b, '!'));
	VA_TEST_TRUE(t, va_str_eq(va_str_view(&b), VA_STR_LIT("a::b::c!")));

	va_arena_destroy(&arena);
}

int
main(void)
{
	const va_test_case_t tests[] = {
		VA_TEST_CASE(test_arena_builder_grows_in_place),
		VA_TEST_CASE(test_arena_builder_survives_replace_all),
	};
	return VA_TEST_RUN(tests);
}
