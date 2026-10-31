// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Tests for the va_string.h additions made after c-commit-checker 0.1.0 (see CHANGELOG.md). */
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>

#include <cmocka.h>
#include <stdint.h>
#include <string.h>

#include "va_arena.h"
#include "va_string.h"

static void
test_parse_long_bases(void **state)
{
	(void)state;
	long v = 0;

	assert_true(va_parse_long(VA_LIT("42"), 10, &v));
	assert_int_equal(v, 42);
	assert_true(va_parse_long(VA_LIT("  -7 "), 10, &v));
	assert_int_equal(v, -7);
	assert_true(va_parse_long(VA_LIT("0x1F"), 0, &v));
	assert_int_equal(v, 31);
	assert_true(va_parse_long(VA_LIT("ff"), 16, &v));
	assert_int_equal(v, 255);
	assert_true(va_parse_long(VA_LIT("12"), 10, NULL));
}

static void
test_parse_long_rejects_garbage(void **state)
{
	(void)state;
	long v = 99;

	assert_false(va_parse_long(VA_LIT(""), 10, &v));
	assert_false(va_parse_long(VA_LIT("12x"), 10, &v));
	assert_false(va_parse_long(VA_LIT("0x"), 10, &v));
	assert_false(va_parse_long(VA_LIT("1 2"), 10, &v));
	assert_false(va_parse_long(VA_LIT("99999999999999999999999"), 10, &v));
	assert_false(va_parse_long(VA_LIT("0x1G"), 0, &v));
	assert_int_equal(v, 99);
}

static void
test_append_hex(void **state)
{
	(void)state;
	VaBuilder b = va_builder();
	const uint8_t data[] = {0x00, 0x0A, 0xFF, 0x7E};

	assert_true(va_append_hex(&b, data, sizeof data));
	assert_string_equal(va_cstr(&b), "000aff7e");
	assert_true(va_append_hex(&b, NULL, 0));
	assert_false(va_append_hex(&b, NULL, 1));
	va_builder_free(&b);
}

static void
test_append_json_escaped(void **state)
{
	(void)state;
	VaBuilder b = va_builder();

	assert_true(va_append_json_escaped(&b, VA_LIT("a\"b\\c\n\r\t\x01z")));
	assert_string_equal(va_cstr(&b), "a\\\"b\\\\c\\n\\r\\t\\u0001z");
	va_builder_free(&b);
}

static void
test_append_unescaped(void **state)
{
	(void)state;
	VaBuilder b = va_builder();

	assert_true(va_append_unescaped(&b, VA_LIT("A\\r\\n\\t\\\\\\x41\\x7e\\\"")));
	assert_int_equal(b.len, 8);
	assert_memory_equal(b.data, "A\r\n\t\\A~\"", 8);
	va_builder_free(&b);
}

static void
test_append_unescaped_embedded_nul(void **state)
{
	(void)state;
	VaBuilder b = va_builder();

	assert_true(va_append_unescaped(&b, VA_LIT("a\\0b")));
	assert_int_equal(b.len, 3);
	assert_int_equal(b.data[1], 0);
	va_builder_free(&b);
}

static void
test_append_unescaped_rejects_bad_escapes(void **state)
{
	(void)state;
	const VaStr bad[] = {VA_LIT("\\"), VA_LIT("\\q"), VA_LIT("\\x"), VA_LIT("\\x4"), VA_LIT("\\xZZ"), VA_LIT("ab\\x4")};

	for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
	{
		VaBuilder b = va_builder();
		assert_false(va_append_unescaped(&b, bad[i]));
		va_builder_free(&b);
	}
}

static void
test_reserve_refuses_overflow(void **state)
{
	(void)state;
	VaBuilder b = va_builder_from(VA_LIT("abc"));

	assert_false(va_reserve(&b, SIZE_MAX));
	assert_false(va_reserve(&b, SIZE_MAX - 3));
	assert_string_equal(va_cstr(&b), "abc");
	va_builder_free(&b);

	VaBuilder huge = va_builder_cap(SIZE_MAX);
	assert_null(huge.data);
}

static void
test_arena_builder_is_empty_string_and_grows_in_place(void **state)
{
	(void)state;
	Arena *arena = arena_create_reserve(1UL << 20, 0);
	assert_non_null(arena);

	VaBuilder b = va_builder_arena(arena, 8);
	assert_string_equal(va_cstr(&b), "");

	assert_true(va_append_char(&b, 'x'));
	const char *first = b.data;
	for (int i = 0; i < 50000; i++)
	{
		assert_true(va_append_char(&b, 'y'));
	}
	assert_ptr_equal(b.data, first); /* last allocation of a reserved arena: no copy, no move */
	assert_int_equal(b.len, 50001);
	assert_int_equal(b.data[0], 'x');
	assert_int_equal(b.data[b.len], '\0');

	va_builder_free(&b); /* must not free arena memory */
	assert_null(b.data);
	arena_destroy(&arena);
}

static void
test_arena_builder_survives_other_allocations(void **state)
{
	(void)state;
	Arena *arena = arena_create_reserve(1UL << 20, 0);
	VaBuilder b = va_builder_arena(arena, 0);

	assert_true(va_append(&b, VA_LIT("hello")));
	assert_non_null(arena_alloc(arena, 64)); /* the builder is no longer the last allocation */
	assert_true(va_append(&b, VA_LIT(", a much longer tail that forces a regrow of the buffer ..........")));
	assert_true(va_append_cstr(&b, "!"));
	assert_true(strncmp(va_cstr(&b), "hello, a much longer tail", 25) == 0);
	arena_destroy(&arena);
}

static void
test_replace_all_keeps_arena(void **state)
{
	(void)state;
	Arena *arena = arena_create_reserve(1UL << 20, 0);
	VaBuilder b = va_builder_arena(arena, 0);

	assert_true(va_append(&b, VA_LIT("a-b-c")));
	assert_true(va_replace_all(&b, VA_LIT("-"), VA_LIT("::")));
	assert_string_equal(va_cstr(&b), "a::b::c");
	assert_ptr_equal(b.arena, arena);
	arena_destroy(&arena);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_parse_long_bases),
		cmocka_unit_test(test_parse_long_rejects_garbage),
		cmocka_unit_test(test_append_hex),
		cmocka_unit_test(test_append_json_escaped),
		cmocka_unit_test(test_append_unescaped),
		cmocka_unit_test(test_append_unescaped_embedded_nul),
		cmocka_unit_test(test_append_unescaped_rejects_bad_escapes),
		cmocka_unit_test(test_reserve_refuses_overflow),
		cmocka_unit_test(test_arena_builder_is_empty_string_and_grows_in_place),
		cmocka_unit_test(test_arena_builder_survives_other_allocations),
		cmocka_unit_test(test_replace_all_keeps_arena),
	};

	return cmocka_run_group_tests(tests, NULL, NULL);
}
