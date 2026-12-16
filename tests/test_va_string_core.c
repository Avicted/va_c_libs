// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Core va_string.h API: views, search, trim, split, parse, builder, transforms. */
#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>

#include <cmocka.h>
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "va_string.h"

static void
test_view_construction(void **state)
{
	(void)state;
	va_str_t s = va_str_from("hello");
	assert_int_equal(s.len, 5);
	assert_int_equal(va_str_from(NULL).len, 0);
	assert_true(va_str_eq(va_str_from_n("hello", 3), VA_STR_LIT("hel")));

	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("abc"));
	assert_true(va_str_eq(va_str_view(&b), VA_STR_LIT("abc")));
	va_str_builder_free(&b);

	char out[4];
	assert_int_equal(va_str_copy_to(VA_STR_LIT("abcdef"), out, sizeof out), 3);
	assert_string_equal(out, "abc");
	assert_int_equal(va_str_copy_to(VA_STR_LIT("ab"), out, sizeof out), 2);
	assert_string_equal(out, "ab");
	assert_int_equal(va_str_copy_to(VA_STR_LIT("ab"), out, 0), 0);

	char *dup = va_str_dup(VA_STR_LIT("copy"));
	assert_non_null(dup);
	assert_string_equal(dup, "copy");
	free(dup);
}

static void
test_compare(void **state)
{
	(void)state;
	assert_true(va_str_eq(VA_STR_LIT("abc"), VA_STR_LIT("abc")));
	assert_false(va_str_eq(VA_STR_LIT("abc"), VA_STR_LIT("abd")));
	assert_false(va_str_eq(VA_STR_LIT("abc"), VA_STR_LIT("ab")));
	assert_true(va_str_eq(VA_STR_LIT(""), va_str_from(NULL)));

	assert_true(va_str_eq_ci(VA_STR_LIT("HeLLo"), VA_STR_LIT("hEllO")));
	assert_false(va_str_eq_ci(VA_STR_LIT("hello"), VA_STR_LIT("hellp")));
	assert_false(va_str_eq_ci(VA_STR_LIT("hello"), VA_STR_LIT("hell")));

	assert_int_equal(va_str_cmp(VA_STR_LIT("abc"), VA_STR_LIT("abc")), 0);
	assert_true(va_str_cmp(VA_STR_LIT("abc"), VA_STR_LIT("abd")) < 0);
	assert_true(va_str_cmp(VA_STR_LIT("abd"), VA_STR_LIT("abc")) > 0);
	assert_true(va_str_cmp(VA_STR_LIT("ab"), VA_STR_LIT("abc")) < 0);
	assert_true(va_str_cmp(VA_STR_LIT("abc"), VA_STR_LIT("ab")) > 0);

	assert_true(va_str_starts_with(VA_STR_LIT("foobar"), VA_STR_LIT("foo")));
	assert_false(va_str_starts_with(VA_STR_LIT("foobar"), VA_STR_LIT("bar")));
	assert_false(va_str_starts_with(VA_STR_LIT("fo"), VA_STR_LIT("foo")));
	assert_true(va_str_ends_with(VA_STR_LIT("foobar"), VA_STR_LIT("bar")));
	assert_false(va_str_ends_with(VA_STR_LIT("foobar"), VA_STR_LIT("foo")));
	assert_false(va_str_ends_with(VA_STR_LIT("ar"), VA_STR_LIT("bar")));
}

static void
test_search(void **state)
{
	(void)state;
	va_str_t s = VA_STR_LIT("one two one three one");
	assert_true(va_str_contains(s, VA_STR_LIT("three")));
	assert_false(va_str_contains(s, VA_STR_LIT("four")));
	assert_int_equal(va_str_index_of(s, VA_STR_LIT("one")), 0);
	assert_int_equal(va_str_index_of(s, VA_STR_LIT("two")), 4);
	assert_int_equal(va_str_index_of(s, VA_STR_LIT("four")), -1);
	assert_int_equal(va_str_last_index_of(s, VA_STR_LIT("one")), 18);
	assert_int_equal(va_str_last_index_of(s, VA_STR_LIT("four")), -1);
	assert_int_equal(va_str_index_of_char(s, 't'), 4);
	assert_int_equal(va_str_index_of_char(s, 'z'), -1);
	assert_int_equal(va_str_count(s, VA_STR_LIT("one")), 3);
	assert_int_equal(va_str_count(s, VA_STR_LIT("zzz")), 0);
	assert_int_equal(va_str_count(VA_STR_LIT("aaaa"), VA_STR_LIT("aa")), 2); /* non-overlapping */
}

static void
test_trim_slice_strip(void **state)
{
	(void)state;
	assert_true(va_str_eq(va_str_trim(VA_STR_LIT(" \t hi \r\n")), VA_STR_LIT("hi")));
	assert_true(va_str_eq(va_str_trim(VA_STR_LIT("   ")), VA_STR_LIT("")));
	assert_true(va_str_eq(va_str_trim_left(VA_STR_LIT("  hi  ")), VA_STR_LIT("hi  ")));
	assert_true(va_str_eq(va_str_trim_right(VA_STR_LIT("  hi  ")), VA_STR_LIT("  hi")));
	assert_true(va_str_eq(va_str_trim_chars(VA_STR_LIT("--==x==--"), VA_STR_LIT("-=")), VA_STR_LIT("x")));

	assert_true(va_str_eq(va_str_substr(VA_STR_LIT("abcdef"), 1, 3), VA_STR_LIT("bcd")));
	assert_true(va_str_eq(va_str_substr(VA_STR_LIT("abcdef"), 4, 100), VA_STR_LIT("ef")));
	assert_true(va_str_eq(va_str_substr(VA_STR_LIT("abcdef"), 10, 2), VA_STR_LIT("")));
	assert_true(va_str_eq(va_str_slice(VA_STR_LIT("abcdef"), 1, 4), VA_STR_LIT("bcd")));
	assert_true(va_str_eq(va_str_slice(VA_STR_LIT("abcdef"), 2, 100), VA_STR_LIT("cdef")));
	assert_true(va_str_eq(va_str_slice(VA_STR_LIT("abcdef"), 4, 2), VA_STR_LIT("")));

	assert_true(va_str_eq(va_str_strip_prefix(VA_STR_LIT("foobar"), VA_STR_LIT("foo")), VA_STR_LIT("bar")));
	assert_true(va_str_eq(va_str_strip_prefix(VA_STR_LIT("foobar"), VA_STR_LIT("xyz")), VA_STR_LIT("foobar")));
	assert_true(va_str_eq(va_str_strip_suffix(VA_STR_LIT("foobar"), VA_STR_LIT("bar")), VA_STR_LIT("foo")));
	assert_true(va_str_eq(va_str_strip_suffix(VA_STR_LIT("foobar"), VA_STR_LIT("xyz")), VA_STR_LIT("foobar")));
}

static void
test_split_and_tokens(void **state)
{
	(void)state;
	va_str_t rest = VA_STR_LIT("a,b,,c");
	va_str_t tok;
	const char *want[] = {"a", "b", "", "c"};
	for (size_t i = 0; i < 4; i++)
	{
		assert_true(va_str_split_next(&rest, ',', &tok));
		assert_true(va_str_eq(tok, va_str_from(want[i])));
	}
	assert_false(va_str_split_next(&rest, ',', &tok));
	assert_null(rest.data);

	rest = VA_STR_LIT("one::two::three");
	assert_true(va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));
	assert_true(va_str_eq(tok, VA_STR_LIT("one")));
	assert_true(va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));
	assert_true(va_str_eq(tok, VA_STR_LIT("two")));
	assert_true(va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));
	assert_true(va_str_eq(tok, VA_STR_LIT("three")));
	assert_false(va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));

	rest = VA_STR_LIT("  alpha, beta;gamma  ");
	assert_true(va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));
	assert_true(va_str_eq(tok, VA_STR_LIT("alpha")));
	assert_true(va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));
	assert_true(va_str_eq(tok, VA_STR_LIT("beta")));
	assert_true(va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));
	assert_true(va_str_eq(tok, VA_STR_LIT("gamma")));
	assert_false(va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));

	va_str_t before;
	va_str_t after;
	assert_true(va_str_cut(VA_STR_LIT("key=value=x"), VA_STR_LIT("="), &before, &after));
	assert_true(va_str_eq(before, VA_STR_LIT("key")));
	assert_true(va_str_eq(after, VA_STR_LIT("value=x")));
	assert_false(va_str_cut(VA_STR_LIT("novalue"), VA_STR_LIT("="), &before, &after));

	va_str_t parts[3];
	assert_int_equal(va_str_split(VA_STR_LIT("x y z w"), ' ', parts, 3), 3);
	assert_true(va_str_eq(parts[0], VA_STR_LIT("x")));
	assert_true(va_str_eq(parts[2], VA_STR_LIT("z")));
	assert_int_equal(va_str_split(VA_STR_LIT("x y"), ' ', parts, 3), 2);
}

/* Under a locale whose decimal separator is a comma, text is still "1.5", and "1,5" is still not a number. */
static void
test_parse_float_ignores_locale(void **state)
{
	(void)state;
	static const char *const candidates[] = {"de_DE.UTF-8", "fi_FI.UTF-8", "sv_SE.UTF-8", "fr_FR.UTF-8",
											 "de_DE.utf8",	"fi_FI.utf8",  "sv_SE.utf8",  "fr_FR.utf8"};
	const char *saved = setlocale(LC_NUMERIC, NULL);
	char previous[64];
	snprintf(previous, sizeof(previous), "%s", saved ? saved : "C");

	bool found = false;
	for (size_t i = 0; i < sizeof(candidates) / sizeof(candidates[0]) && !found; i++)
	{
		const char *name = setlocale(LC_NUMERIC, candidates[i]);
		found = name && localeconv()->decimal_point[0] == ',';
	}
	if (!found)
	{
		setlocale(LC_NUMERIC, previous);
		skip(); /* no comma-decimal locale installed */
	}

	double d = 0;
	bool dot = va_str_parse_double(VA_STR_LIT("1.5"), &d);
	bool dot_value = fabs(d - 1.5) < 1e-12;
	bool exp_ok = va_str_parse_double(VA_STR_LIT("-2.25e2"), &d) && fabs(d + 225.0) < 1e-9;
	float f = 0;
	bool flt = va_str_parse_float(VA_STR_LIT(" 0.25 "), &f) && fabsf(f - 0.25f) < 1e-6f;
	bool comma = va_str_parse_double(VA_STR_LIT("1,5"), &d);
	bool two_points = va_str_parse_double(VA_STR_LIT("1.5.2"), &d);
	setlocale(LC_NUMERIC, previous);

	assert_true(dot);
	assert_true(dot_value);
	assert_true(exp_ok);
	assert_true(flt);
	assert_false(comma);
	assert_false(two_points);
}

static void
test_parse_numbers(void **state)
{
	(void)state;
	long l = 0;
	assert_true(va_str_parse_int(VA_STR_LIT("-123"), &l));
	assert_int_equal(l, -123);
	assert_false(va_str_parse_int(VA_STR_LIT("12a"), &l));
	assert_false(va_str_parse_int(VA_STR_LIT(""), &l));

	int32_t i32 = 0;
	assert_true(va_str_parse_i32(VA_STR_LIT("2147483647"), &i32));
	assert_int_equal(i32, INT32_MAX);
	assert_false(va_str_parse_i32(VA_STR_LIT("2147483648"), &i32));
	assert_true(va_str_parse_i32(VA_STR_LIT("-2147483648"), &i32));
	assert_int_equal(i32, INT32_MIN);

	float f = 0;
	assert_true(va_str_parse_float(VA_STR_LIT("1.5"), &f));
	assert_true(fabsf(f - 1.5f) < 1e-6f);
	assert_false(va_str_parse_float(VA_STR_LIT("1.5x"), &f));
	assert_false(va_str_parse_float(VA_STR_LIT(""), &f));

	double d = 0;
	assert_true(va_str_parse_double(VA_STR_LIT("-2.25e2"), &d));
	assert_true(fabs(d + 225.0) < 1e-9);
	assert_false(va_str_parse_double(VA_STR_LIT("abc"), &d));
	assert_false(va_str_parse_double(VA_STR_LIT("1e999"), &d));

	bool b = false;
	assert_true(va_str_parse_bool(VA_STR_LIT("true"), &b));
	assert_true(b);
	assert_true(va_str_parse_bool(VA_STR_LIT("false"), &b));
	assert_false(b);
	assert_false(va_str_parse_bool(VA_STR_LIT("maybe"), &b));
}

static void
test_builder_append(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();
	assert_true(va_str_append(&b, VA_STR_LIT("ab")));
	assert_true(va_str_append_cstr(&b, "cd"));
	assert_true(va_str_append_char(&b, 'e'));
	assert_true(va_str_append_repeat(&b, '-', 3));
	assert_true(va_str_appendf(&b, "[%d:%s]", 7, "x"));
	assert_string_equal(va_str_cstr(&b), "abcde---[7:x]");

	va_str_t parts[] = {VA_STR_LIT("a"), VA_STR_LIT("b"), VA_STR_LIT("c")};
	va_str_builder_reset(&b);
	assert_int_equal(b.len, 0);
	assert_true(va_str_join(&b, parts, 3, VA_STR_LIT(", ")));
	assert_string_equal(va_str_cstr(&b), "a, b, c");

	va_str_builder_reset(&b);
	assert_true(va_str_append_hex(&b, "\x01\xab\xff", 3));
	assert_string_equal(va_str_cstr(&b), "01abff");
	va_str_builder_free(&b);

	b = va_str_builder_cap(64);
	assert_true(b.cap >= 64);
	assert_string_equal(va_str_cstr(&b), "");
	va_str_builder_free(&b);
	assert_null(va_str_builder().data);
}

static void
test_builder_transforms(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("Hello, World"));
	va_str_to_upper(&b);
	assert_string_equal(va_str_cstr(&b), "HELLO, WORLD");
	va_str_to_lower(&b);
	assert_string_equal(va_str_cstr(&b), "hello, world");
	va_str_reverse(&b);
	assert_string_equal(va_str_cstr(&b), "dlrow ,olleh");

	va_str_builder_reset(&b);
	assert_true(va_str_append(&b, VA_STR_LIT("aXbXc")));
	assert_true(va_str_replace_all(&b, VA_STR_LIT("X"), VA_STR_LIT("--")));
	assert_string_equal(va_str_cstr(&b), "a--b--c");
	assert_true(va_str_replace_all(&b, VA_STR_LIT("--"), VA_STR_LIT("")));
	assert_string_equal(va_str_cstr(&b), "abc");
	assert_true(va_str_pad_right(&b, 6, '.'));
	assert_string_equal(va_str_cstr(&b), "abc...");
	assert_true(va_str_pad_right(&b, 2, '.')); /* already wider: unchanged */
	assert_string_equal(va_str_cstr(&b), "abc...");
	va_str_builder_free(&b);
}

static void
test_robust_against_misuse(void **state)
{
	(void)state;
	assert_false(va_str_append(NULL, VA_STR_LIT("x")));
	assert_false(va_str_append_cstr(NULL, "x"));
	assert_false(va_str_appendf(NULL, "x"));
	va_str_builder_t b = va_str_builder();
	assert_true(va_str_append(&b, VA_STR_LIT("")));
	assert_false(va_str_append(&b, (va_str_t){NULL, 3}));
	assert_true(va_str_replace_all(&b, VA_STR_LIT("a"), VA_STR_LIT("b"))); /* empty builder */
	va_str_builder_free(&b);
	va_str_builder_free(NULL);
	assert_false(va_str_reserve(&b, SIZE_MAX)); /* overflow is refused, not wrapped */
}

static void
test_empty_and_oversized_needles(void **state)
{
	(void)state;
	va_str_t s = VA_STR_LIT("hello");
	va_str_t empty = VA_STR_LIT("");
	va_str_t long_needle = VA_STR_LIT("hello world");
	assert_true(va_str_starts_with(s, empty));
	assert_true(va_str_ends_with(s, empty));
	assert_int_equal(va_str_index_of(s, empty), 0);
	assert_int_equal(va_str_last_index_of(s, empty), 5);
	assert_int_equal(va_str_index_of(s, long_needle), -1);
	assert_int_equal(va_str_last_index_of(s, long_needle), -1);
	assert_int_equal(va_str_count(s, empty), 0);
	assert_int_equal(va_str_count(s, long_needle), 0);
	assert_true(va_str_eq(va_str_slice(s, 9, 20), empty)); /* start past the end clamps */
	bool b = true;
	assert_false(va_str_parse_i32(VA_STR_LIT("3000000000"), &(int32_t){0})); /* fits long, not int32 */
	assert_true(va_str_parse_bool(VA_STR_LIT("true"), &b));
}

static void
test_null_arguments_are_refused(void **state)
{
	(void)state;
	va_str_t tok;
	va_str_t rest = VA_STR_LIT("a,b");
	va_str_t pieces[2];
	assert_false(va_str_split_next(NULL, ',', &tok));
	assert_false(va_str_split_next(&rest, ',', NULL));
	assert_int_equal(va_str_split(rest, ',', NULL, 2), 0);
	assert_int_equal(va_str_split(rest, ',', pieces, 0), 0);

	va_str_builder_t b = va_str_builder();
	assert_false(va_str_reserve(NULL, 1));
	assert_false(va_str_append_char(NULL, 'x'));
	assert_false(va_str_append_repeat(NULL, 'x', 3));
	assert_true(va_str_append_repeat(&b, 'x', 0)); /* nothing to add */
	assert_true(va_str_append_cstr(&b, NULL));
	assert_false(va_str_appendf(&b, NULL));
	assert_false(va_str_join(NULL, pieces, 2, VA_STR_LIT(",")));
	assert_true(va_str_join(&b, NULL, 2, VA_STR_LIT(","))); /* nothing to join */
	assert_false(va_str_append_hex(NULL, "ab", 2));
	assert_false(va_str_append_json_escaped(NULL, VA_STR_LIT("x")));
	assert_false(va_str_append_unescaped(NULL, VA_STR_LIT("x")));
	assert_false(va_str_replace_all(NULL, VA_STR_LIT("a"), VA_STR_LIT("b")));
	assert_false(va_str_replace_all(&b, VA_STR_LIT(""), VA_STR_LIT("b"))); /* empty pattern */
	assert_string_equal(va_str_cstr(NULL), "");

	/* transforms on a builder with no buffer, or nothing worth changing, do nothing */
	va_str_to_upper(NULL);
	va_str_to_lower(NULL);
	va_str_reverse(NULL);
	va_str_to_upper(&b);
	va_str_to_lower(&b);
	va_str_reverse(&b);
	assert_string_equal(va_str_cstr(&b), "");
	va_str_builder_free(&b);
}

static void
test_replace_all_without_a_match_keeps_the_text(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("abc"));
	assert_true(va_str_replace_all(&b, VA_STR_LIT("zz"), VA_STR_LIT("y")));
	assert_string_equal(va_str_cstr(&b), "abc");
	va_str_builder_free(&b);
}

static void
test_join_with_empty_separator_and_json_controls(void **state)
{
	(void)state;
	const va_str_t parts[] = {VA_STR_LIT("a"), VA_STR_LIT("b")};
	va_str_builder_t b = va_str_builder();
	assert_true(va_str_join(&b, parts, 2, VA_STR_LIT("")));
	assert_string_equal(va_str_cstr(&b), "ab");
	va_str_builder_reset(&b);
	assert_true(va_str_append_json_escaped(&b, VA_STR_LIT("\b\f\r\t\n\x01")));
	assert_string_equal(va_str_cstr(&b), "\\b\\f\\r\\t\\n\\u0001");
	va_str_builder_free(&b);
}

static void
test_unescape_rejects_malformed_input(void **state)
{
	(void)state;
	va_str_builder_t b = va_str_builder();
	assert_false(va_str_append_unescaped(&b, VA_STR_LIT("trailing backslash\\")));
	assert_false(va_str_append_unescaped(&b, VA_STR_LIT("\\q")));	/* unknown escape */
	assert_false(va_str_append_unescaped(&b, VA_STR_LIT("\\x4")));	/* short hex escape */
	assert_false(va_str_append_unescaped(&b, VA_STR_LIT("\\xZZ"))); /* not hex */
	va_str_builder_free(&b);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_view_construction),
		cmocka_unit_test(test_compare),
		cmocka_unit_test(test_search),
		cmocka_unit_test(test_trim_slice_strip),
		cmocka_unit_test(test_split_and_tokens),
		cmocka_unit_test(test_parse_numbers),
		cmocka_unit_test(test_parse_float_ignores_locale),
		cmocka_unit_test(test_builder_append),
		cmocka_unit_test(test_builder_transforms),
		cmocka_unit_test(test_robust_against_misuse),
		cmocka_unit_test(test_empty_and_oversized_needles),
		cmocka_unit_test(test_null_arguments_are_refused),
		cmocka_unit_test(test_replace_all_without_a_match_keeps_the_text),
		cmocka_unit_test(test_join_with_empty_separator_and_json_controls),
		cmocka_unit_test(test_unescape_rejects_malformed_input),
	};
	return cmocka_run_group_tests(tests, NULL, NULL);
}
