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

	assert_true(va_str_parse_long(VA_STR_LIT("42"), 10, &v));
	assert_int_equal(v, 42);
	assert_true(va_str_parse_long(VA_STR_LIT("  -7 "), 10, &v));
	assert_int_equal(v, -7);
	assert_true(va_str_parse_long(VA_STR_LIT("0x1F"), 0, &v));
	assert_int_equal(v, 31);
	assert_true(va_str_parse_long(VA_STR_LIT("ff"), 16, &v));
	assert_int_equal(v, 255);
	assert_true(va_str_parse_long(VA_STR_LIT("12"), 10, NULL));
}

static void
test_parse_long_rejects_garbage(void **state)
{
	(void)state;
	long v = 99;

	assert_false(va_str_parse_long(VA_STR_LIT(""), 10, &v));
	assert_false(va_str_parse_long(VA_STR_LIT("12x"), 10, &v));
	assert_false(va_str_parse_long(VA_STR_LIT("0x"), 10, &v));
	assert_false(va_str_parse_long(VA_STR_LIT("1 2"), 10, &v));
	assert_false(va_str_parse_long(VA_STR_LIT("99999999999999999999999"), 10, &v));
	assert_false(va_str_parse_long(VA_STR_LIT("0x1G"), 0, &v));
	assert_int_equal(v, 99);
}

static void
test_append_hex(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();
	const uint8_t data[] = {0x00, 0x0A, 0xFF, 0x7E};

	assert_true(va_str_append_hex(&b, data, sizeof data));
	assert_string_equal(va_str_cstr(&b), "000aff7e");
	assert_true(va_str_append_hex(&b, NULL, 0));
	assert_false(va_str_append_hex(&b, NULL, 1));
	va_str_builder_free(&b);
}

static void
test_append_hex_decoded(void **state)
{
	(void)state;
	const uint8_t want[] = {0x01, 0x03, 0x00, 0xAB, 0xFF};
	const va_str_t good[] = {VA_STR_LIT("010300abff"), VA_STR_LIT("01 03 00 AB ff"),
							 VA_STR_LIT("0x01,0x03:0x00\tAb\r\nFF"), VA_STR_LIT("  01 03 00 ab ff  ")};

	for (size_t i = 0; i < sizeof good / sizeof good[0]; i++)
	{
		va_str_builder_t b = va_str_builder();
		assert_true(va_str_append_hex_decoded(&b, good[i]));
		assert_int_equal(b.len, sizeof want);
		assert_memory_equal(b.data, want, sizeof want);
		va_str_builder_free(&b);
	}

	/* round trip with the encoder, including a NUL byte */
	const uint8_t raw[] = {0x00, 0x7F, 0x80, 0xFE};
	va_str_builder_t hex = va_str_builder();
	va_str_builder_t back = va_str_builder();
	assert_true(va_str_append_hex(&hex, raw, sizeof raw));
	assert_true(va_str_append_hex_decoded(&back, va_str_view(&hex)));
	assert_int_equal(back.len, sizeof raw);
	assert_memory_equal(back.data, raw, sizeof raw);
	va_str_builder_free(&hex);
	va_str_builder_free(&back);
}

static void
test_append_hex_decoded_edges(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();

	/* empty input is fine and appends nothing; NULL data with len 0 too */
	assert_true(va_str_append_hex_decoded(&b, VA_STR_LIT("")));
	assert_true(va_str_append_hex_decoded(&b, (va_str_t){NULL, 0}));
	assert_int_equal(b.len, 0);
	assert_false(va_str_append_hex_decoded(&b, (va_str_t){NULL, 2}));
	assert_false(va_str_append_hex_decoded(NULL, VA_STR_LIT("00")));
	va_str_builder_free(&b);

	const va_str_t bad[] = {VA_STR_LIT("0"),  VA_STR_LIT("012"),  VA_STR_LIT("0 1"), VA_STR_LIT("zz"),
							VA_STR_LIT("0g"), VA_STR_LIT("0x"),	  VA_STR_LIT("0x0"), VA_STR_LIT("x01"),
							VA_STR_LIT("-1"), VA_STR_LIT("01 0x")};
	for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
	{
		va_str_builder_t r = va_str_builder();
		assert_false(va_str_append_hex_decoded(&r, bad[i]));
		va_str_builder_free(&r);
	}
}

static void
test_append_json_escaped(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();

	assert_true(va_str_append_json_escaped(&b, VA_STR_LIT("a\"b\\c\n\r\t\x01z")));
	assert_string_equal(va_str_cstr(&b), "a\\\"b\\\\c\\n\\r\\t\\u0001z");
	va_str_builder_free(&b);
}

static void
test_append_unescaped(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();

	assert_true(va_str_append_unescaped(&b, VA_STR_LIT("A\\r\\n\\t\\\\\\x41\\x7e\\\"")));
	assert_int_equal(b.len, 8);
	assert_memory_equal(b.data, "A\r\n\t\\A~\"", 8);
	va_str_builder_free(&b);
}

static void
test_append_unescaped_embedded_nul(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();

	assert_true(va_str_append_unescaped(&b, VA_STR_LIT("a\\0b")));
	assert_int_equal(b.len, 3);
	assert_int_equal(b.data[1], 0);
	va_str_builder_free(&b);
}

static void
test_append_unescaped_rejects_bad_escapes(void **state)
{
	(void)state;
	const va_str_t bad[] = {VA_STR_LIT("\\"),	VA_STR_LIT("\\q"),	 VA_STR_LIT("\\x"),
							VA_STR_LIT("\\x4"), VA_STR_LIT("\\xZZ"), VA_STR_LIT("ab\\x4")};

	for (size_t i = 0; i < sizeof bad / sizeof bad[0]; i++)
	{
		va_str_builder_t b = va_str_builder();
		assert_false(va_str_append_unescaped(&b, bad[i]));
		va_str_builder_free(&b);
	}
}

static void
test_reserve_refuses_overflow(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("abc"));

	assert_false(va_str_reserve(&b, SIZE_MAX));
	assert_false(va_str_reserve(&b, SIZE_MAX - 3));
	assert_string_equal(va_str_cstr(&b), "abc");
	va_str_builder_free(&b);

	va_str_builder_t huge = va_str_builder_cap(SIZE_MAX);
	assert_null(huge.data);
}

static void
test_arena_builder_is_empty_string_and_grows_in_place(void **state)
{
	(void)state;
	va_arena_t *arena = va_arena_create_reserve(1UL << 20, 0);
	assert_non_null(arena);

	va_str_builder_t b = va_str_builder_arena(arena, 8);
	assert_string_equal(va_str_cstr(&b), "");

	assert_true(va_str_append_char(&b, 'x'));
	const char *first = b.data;
	for (int i = 0; i < 50000; i++)
	{
		assert_true(va_str_append_char(&b, 'y'));
	}
	assert_ptr_equal(b.data, first); /* last allocation of a reserved arena: no copy, no move */
	assert_int_equal(b.len, 50001);
	assert_int_equal(b.data[0], 'x');
	assert_int_equal(b.data[b.len], '\0');

	va_str_builder_free(&b); /* must not free arena memory */
	assert_null(b.data);
	va_arena_destroy(&arena);
}

static void
test_arena_builder_survives_other_allocations(void **state)
{
	(void)state;
	va_arena_t *arena = va_arena_create_reserve(1UL << 20, 0);
	va_str_builder_t b = va_str_builder_arena(arena, 0);

	assert_true(va_str_append(&b, VA_STR_LIT("hello")));
	assert_non_null(va_arena_alloc(arena, 64)); /* the builder is no longer the last allocation */
	assert_true(va_str_append(&b, VA_STR_LIT(", a much longer tail that forces a regrow of the buffer ..........")));
	assert_true(va_str_append_cstr(&b, "!"));
	assert_true(strncmp(va_str_cstr(&b), "hello, a much longer tail", 25) == 0);
	va_arena_destroy(&arena);
}

static void
test_replace_all_keeps_arena(void **state)
{
	(void)state;
	va_arena_t *arena = va_arena_create_reserve(1UL << 20, 0);
	va_str_builder_t b = va_str_builder_arena(arena, 0);

	assert_true(va_str_append(&b, VA_STR_LIT("a-b-c")));
	assert_true(va_str_replace_all(&b, VA_STR_LIT("-"), VA_STR_LIT("::")));
	assert_string_equal(va_str_cstr(&b), "a::b::c");
	assert_ptr_equal(b.arena, arena);
	va_arena_destroy(&arena);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_parse_long_bases),
		cmocka_unit_test(test_parse_long_rejects_garbage),
		cmocka_unit_test(test_append_hex),
		cmocka_unit_test(test_append_hex_decoded),
		cmocka_unit_test(test_append_hex_decoded_edges),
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
