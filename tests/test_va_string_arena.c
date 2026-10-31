// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* VA_STRING_ARENA: a va_builder_t whose storage lives in a va_arena.h arena_t. */
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>

#include <cmocka.h>
#include <stdint.h>
#include <string.h>

#include "va_arena.h"
#include "va_string.h"

static void
test_arena_builder_grows_in_place(void **state)
{
	(void)state;
	arena_t *arena = arena_create(4096);
	assert_non_null(arena);

	va_builder_t b = va_builder_arena(arena, 8);
	assert_non_null(b.data);
	for (int i = 0; i < 200; i++)
	{
		assert_true(va_append_cstr(&b, "0123456789"));
	}
	assert_int_equal(b.len, 2000);
	assert_int_equal(strlen(va_cstr(&b)), 2000);

	va_builder_free(&b); /* a no-op: the arena owns the memory */
	arena_destroy(&arena);
}

static void
test_arena_builder_survives_replace_all(void **state)
{
	(void)state;
	arena_t *arena = arena_create(4096);
	assert_non_null(arena);

	va_builder_t b = va_builder_arena(arena, 0);
	assert_true(va_append(&b, VA_LIT("a-b-c")));
	assert_true(va_replace_all(&b, VA_LIT("-"), VA_LIT("::")));
	assert_true(va_eq(va_view(&b), VA_LIT("a::b::c")));
	assert_true(va_append_char(&b, '!'));
	assert_true(va_eq(va_view(&b), VA_LIT("a::b::c!")));

	arena_destroy(&arena);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_arena_builder_grows_in_place),
		cmocka_unit_test(test_arena_builder_survives_replace_all),
	};
	return cmocka_run_group_tests(tests, NULL, NULL);
}
