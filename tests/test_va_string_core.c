// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Core va_string.h API: views, search, trim, split, parse, builder, transforms. */
#include <stdarg.h>
#include <stddef.h>

#include "va_test.h"
#include <locale.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>

#include "va_string.h"

static void
test_view_construction(va_test_t *t)
{
	va_str_t s = va_str_from("hello");
	VA_TEST_INT_EQ(t, s.len, 5);
	VA_TEST_INT_EQ(t, va_str_from(NULL).len, 0);
	VA_TEST_TRUE(t, va_str_eq(va_str_from_n("hello", 3), VA_STR_LIT("hel")));

	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("abc"));
	VA_TEST_TRUE(t, va_str_eq(va_str_view(&b), VA_STR_LIT("abc")));
	va_str_builder_free(&b);

	char out[4];
	VA_TEST_INT_EQ(t, va_str_copy_to(VA_STR_LIT("abcdef"), out, sizeof out), 3);
	VA_TEST_STR_EQ(t, out, "abc");
	VA_TEST_INT_EQ(t, va_str_copy_to(VA_STR_LIT("ab"), out, sizeof out), 2);
	VA_TEST_STR_EQ(t, out, "ab");
	VA_TEST_INT_EQ(t, va_str_copy_to(VA_STR_LIT("ab"), out, 0), 0);

	char *dup = va_str_dup(VA_STR_LIT("copy"));
	VA_TEST_NOT_NULL(t, dup);
	VA_TEST_STR_EQ(t, dup, "copy");
	free(dup);
}

static void
test_compare(va_test_t *t)
{
	VA_TEST_TRUE(t, va_str_eq(VA_STR_LIT("abc"), VA_STR_LIT("abc")));
	VA_TEST_FALSE(t, va_str_eq(VA_STR_LIT("abc"), VA_STR_LIT("abd")));
	VA_TEST_FALSE(t, va_str_eq(VA_STR_LIT("abc"), VA_STR_LIT("ab")));
	VA_TEST_TRUE(t, va_str_eq(VA_STR_LIT(""), va_str_from(NULL)));

	VA_TEST_TRUE(t, va_str_eq_ci(VA_STR_LIT("HeLLo"), VA_STR_LIT("hEllO")));
	VA_TEST_FALSE(t, va_str_eq_ci(VA_STR_LIT("hello"), VA_STR_LIT("hellp")));
	VA_TEST_FALSE(t, va_str_eq_ci(VA_STR_LIT("hello"), VA_STR_LIT("hell")));

	VA_TEST_INT_EQ(t, va_str_cmp(VA_STR_LIT("abc"), VA_STR_LIT("abc")), 0);
	VA_TEST_TRUE(t, va_str_cmp(VA_STR_LIT("abc"), VA_STR_LIT("abd")) < 0);
	VA_TEST_TRUE(t, va_str_cmp(VA_STR_LIT("abd"), VA_STR_LIT("abc")) > 0);
	VA_TEST_TRUE(t, va_str_cmp(VA_STR_LIT("ab"), VA_STR_LIT("abc")) < 0);
	VA_TEST_TRUE(t, va_str_cmp(VA_STR_LIT("abc"), VA_STR_LIT("ab")) > 0);

	VA_TEST_TRUE(t, va_str_starts_with(VA_STR_LIT("foobar"), VA_STR_LIT("foo")));
	VA_TEST_FALSE(t, va_str_starts_with(VA_STR_LIT("foobar"), VA_STR_LIT("bar")));
	VA_TEST_FALSE(t, va_str_starts_with(VA_STR_LIT("fo"), VA_STR_LIT("foo")));
	VA_TEST_TRUE(t, va_str_ends_with(VA_STR_LIT("foobar"), VA_STR_LIT("bar")));
	VA_TEST_FALSE(t, va_str_ends_with(VA_STR_LIT("foobar"), VA_STR_LIT("foo")));
	VA_TEST_FALSE(t, va_str_ends_with(VA_STR_LIT("ar"), VA_STR_LIT("bar")));
}

static void
test_search(va_test_t *t)
{
	va_str_t s = VA_STR_LIT("one two one three one");
	VA_TEST_TRUE(t, va_str_contains(s, VA_STR_LIT("three")));
	VA_TEST_FALSE(t, va_str_contains(s, VA_STR_LIT("four")));
	VA_TEST_INT_EQ(t, va_str_index_of(s, VA_STR_LIT("one")), 0);
	VA_TEST_INT_EQ(t, va_str_index_of(s, VA_STR_LIT("two")), 4);
	VA_TEST_INT_EQ(t, va_str_index_of(s, VA_STR_LIT("four")), -1);
	VA_TEST_INT_EQ(t, va_str_last_index_of(s, VA_STR_LIT("one")), 18);
	VA_TEST_INT_EQ(t, va_str_last_index_of(s, VA_STR_LIT("four")), -1);
	VA_TEST_INT_EQ(t, va_str_index_of_char(s, 't'), 4);
	VA_TEST_INT_EQ(t, va_str_index_of_char(s, 'z'), -1);
	VA_TEST_INT_EQ(t, va_str_count(s, VA_STR_LIT("one")), 3);
	VA_TEST_INT_EQ(t, va_str_count(s, VA_STR_LIT("zzz")), 0);
	VA_TEST_INT_EQ(t, va_str_count(VA_STR_LIT("aaaa"), VA_STR_LIT("aa")), 2); /* non-overlapping */
}

static void
test_trim_slice_strip(va_test_t *t)
{
	VA_TEST_TRUE(t, va_str_eq(va_str_trim(VA_STR_LIT(" \t hi \r\n")), VA_STR_LIT("hi")));
	VA_TEST_TRUE(t, va_str_eq(va_str_trim(VA_STR_LIT("   ")), VA_STR_LIT("")));
	VA_TEST_TRUE(t, va_str_eq(va_str_trim_left(VA_STR_LIT("  hi  ")), VA_STR_LIT("hi  ")));
	VA_TEST_TRUE(t, va_str_eq(va_str_trim_right(VA_STR_LIT("  hi  ")), VA_STR_LIT("  hi")));
	VA_TEST_TRUE(t, va_str_eq(va_str_trim_chars(VA_STR_LIT("--==x==--"), VA_STR_LIT("-=")), VA_STR_LIT("x")));

	VA_TEST_TRUE(t, va_str_eq(va_str_substr(VA_STR_LIT("abcdef"), 1, 3), VA_STR_LIT("bcd")));
	VA_TEST_TRUE(t, va_str_eq(va_str_substr(VA_STR_LIT("abcdef"), 4, 100), VA_STR_LIT("ef")));
	VA_TEST_TRUE(t, va_str_eq(va_str_substr(VA_STR_LIT("abcdef"), 10, 2), VA_STR_LIT("")));
	VA_TEST_TRUE(t, va_str_eq(va_str_slice(VA_STR_LIT("abcdef"), 1, 4), VA_STR_LIT("bcd")));
	VA_TEST_TRUE(t, va_str_eq(va_str_slice(VA_STR_LIT("abcdef"), 2, 100), VA_STR_LIT("cdef")));
	VA_TEST_TRUE(t, va_str_eq(va_str_slice(VA_STR_LIT("abcdef"), 4, 2), VA_STR_LIT("")));

	VA_TEST_TRUE(t, va_str_eq(va_str_strip_prefix(VA_STR_LIT("foobar"), VA_STR_LIT("foo")), VA_STR_LIT("bar")));
	VA_TEST_TRUE(t, va_str_eq(va_str_strip_prefix(VA_STR_LIT("foobar"), VA_STR_LIT("xyz")), VA_STR_LIT("foobar")));
	VA_TEST_TRUE(t, va_str_eq(va_str_strip_suffix(VA_STR_LIT("foobar"), VA_STR_LIT("bar")), VA_STR_LIT("foo")));
	VA_TEST_TRUE(t, va_str_eq(va_str_strip_suffix(VA_STR_LIT("foobar"), VA_STR_LIT("xyz")), VA_STR_LIT("foobar")));
}

static void
test_split_and_tokens(va_test_t *t)
{
	va_str_t rest = VA_STR_LIT("a,b,,c");
	va_str_t tok;
	const char *want[] = {"a", "b", "", "c"};
	for (size_t i = 0; i < 4; i++)
	{
		VA_TEST_TRUE(t, va_str_split_next(&rest, ',', &tok));
		VA_TEST_TRUE(t, va_str_eq(tok, va_str_from(want[i])));
	}
	VA_TEST_FALSE(t, va_str_split_next(&rest, ',', &tok));
	VA_TEST_NULL(t, rest.data);

	rest = VA_STR_LIT("one::two::three");
	VA_TEST_TRUE(t, va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));
	VA_TEST_TRUE(t, va_str_eq(tok, VA_STR_LIT("one")));
	VA_TEST_TRUE(t, va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));
	VA_TEST_TRUE(t, va_str_eq(tok, VA_STR_LIT("two")));
	VA_TEST_TRUE(t, va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));
	VA_TEST_TRUE(t, va_str_eq(tok, VA_STR_LIT("three")));
	VA_TEST_FALSE(t, va_str_split_next_str(&rest, VA_STR_LIT("::"), &tok));

	rest = VA_STR_LIT("  alpha, beta;gamma  ");
	VA_TEST_TRUE(t, va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));
	VA_TEST_TRUE(t, va_str_eq(tok, VA_STR_LIT("alpha")));
	VA_TEST_TRUE(t, va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));
	VA_TEST_TRUE(t, va_str_eq(tok, VA_STR_LIT("beta")));
	VA_TEST_TRUE(t, va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));
	VA_TEST_TRUE(t, va_str_eq(tok, VA_STR_LIT("gamma")));
	VA_TEST_FALSE(t, va_str_next_token(&rest, VA_STR_LIT(" ,;"), &tok));

	va_str_t before;
	va_str_t after;
	VA_TEST_TRUE(t, va_str_cut(VA_STR_LIT("key=value=x"), VA_STR_LIT("="), &before, &after));
	VA_TEST_TRUE(t, va_str_eq(before, VA_STR_LIT("key")));
	VA_TEST_TRUE(t, va_str_eq(after, VA_STR_LIT("value=x")));
	VA_TEST_FALSE(t, va_str_cut(VA_STR_LIT("novalue"), VA_STR_LIT("="), &before, &after));

	va_str_t parts[3];
	VA_TEST_INT_EQ(t, va_str_split(VA_STR_LIT("x y z w"), ' ', parts, 3), 3);
	VA_TEST_TRUE(t, va_str_eq(parts[0], VA_STR_LIT("x")));
	VA_TEST_TRUE(t, va_str_eq(parts[2], VA_STR_LIT("z")));
	VA_TEST_INT_EQ(t, va_str_split(VA_STR_LIT("x y"), ' ', parts, 3), 2);
}

/* Under a locale whose decimal separator is a comma, text is still "1.5", and "1,5" is still not a number. */
static void
test_parse_float_ignores_locale(va_test_t *t)
{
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
		return; /* no comma-decimal locale installed: nothing to check */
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

	VA_TEST_TRUE(t, dot);
	VA_TEST_TRUE(t, dot_value);
	VA_TEST_TRUE(t, exp_ok);
	VA_TEST_TRUE(t, flt);
	VA_TEST_FALSE(t, comma);
	VA_TEST_FALSE(t, two_points);
}

static void
test_parse_numbers(va_test_t *t)
{
	long l = 0;
	VA_TEST_TRUE(t, va_str_parse_int(VA_STR_LIT("-123"), &l));
	VA_TEST_INT_EQ(t, l, -123);
	VA_TEST_FALSE(t, va_str_parse_int(VA_STR_LIT("12a"), &l));
	VA_TEST_FALSE(t, va_str_parse_int(VA_STR_LIT(""), &l));

	int32_t i32 = 0;
	VA_TEST_TRUE(t, va_str_parse_i32(VA_STR_LIT("2147483647"), &i32));
	VA_TEST_INT_EQ(t, i32, INT32_MAX);
	VA_TEST_FALSE(t, va_str_parse_i32(VA_STR_LIT("2147483648"), &i32));
	VA_TEST_TRUE(t, va_str_parse_i32(VA_STR_LIT("-2147483648"), &i32));
	VA_TEST_INT_EQ(t, i32, INT32_MIN);

	float f = 0;
	VA_TEST_TRUE(t, va_str_parse_float(VA_STR_LIT("1.5"), &f));
	VA_TEST_TRUE(t, fabsf(f - 1.5f) < 1e-6f);
	VA_TEST_FALSE(t, va_str_parse_float(VA_STR_LIT("1.5x"), &f));
	VA_TEST_FALSE(t, va_str_parse_float(VA_STR_LIT(""), &f));

	double d = 0;
	VA_TEST_TRUE(t, va_str_parse_double(VA_STR_LIT("-2.25e2"), &d));
	VA_TEST_TRUE(t, fabs(d + 225.0) < 1e-9);
	VA_TEST_FALSE(t, va_str_parse_double(VA_STR_LIT("abc"), &d));
	VA_TEST_FALSE(t, va_str_parse_double(VA_STR_LIT("1e999"), &d));

	bool b = false;
	VA_TEST_TRUE(t, va_str_parse_bool(VA_STR_LIT("true"), &b));
	VA_TEST_TRUE(t, b);
	VA_TEST_TRUE(t, va_str_parse_bool(VA_STR_LIT("false"), &b));
	VA_TEST_FALSE(t, b);
	VA_TEST_FALSE(t, va_str_parse_bool(VA_STR_LIT("maybe"), &b));
}

static void
test_builder_append(va_test_t *t)
{
	va_str_builder_t b = va_str_builder();
	VA_TEST_TRUE(t, va_str_append(&b, VA_STR_LIT("ab")));
	VA_TEST_TRUE(t, va_str_append_cstr(&b, "cd"));
	VA_TEST_TRUE(t, va_str_append_char(&b, 'e'));
	VA_TEST_TRUE(t, va_str_append_repeat(&b, '-', 3));
	VA_TEST_TRUE(t, va_str_appendf(&b, "[%d:%s]", 7, "x"));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "abcde---[7:x]");

	va_str_t parts[] = {VA_STR_LIT("a"), VA_STR_LIT("b"), VA_STR_LIT("c")};
	va_str_builder_reset(&b);
	VA_TEST_INT_EQ(t, b.len, 0);
	VA_TEST_TRUE(t, va_str_join(&b, parts, 3, VA_STR_LIT(", ")));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "a, b, c");

	va_str_builder_reset(&b);
	VA_TEST_TRUE(t, va_str_append_hex(&b, "\x01\xab\xff", 3));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "01abff");
	va_str_builder_free(&b);

	b = va_str_builder_cap(64);
	VA_TEST_TRUE(t, b.cap >= 64);
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "");
	va_str_builder_free(&b);
	VA_TEST_NULL(t, va_str_builder().data);
}

static void
test_builder_transforms(va_test_t *t)
{
	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("Hello, World"));
	va_str_to_upper(&b);
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "HELLO, WORLD");
	va_str_to_lower(&b);
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "hello, world");
	va_str_reverse(&b);
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "dlrow ,olleh");

	va_str_builder_reset(&b);
	VA_TEST_TRUE(t, va_str_append(&b, VA_STR_LIT("aXbXc")));
	VA_TEST_TRUE(t, va_str_replace_all(&b, VA_STR_LIT("X"), VA_STR_LIT("--")));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "a--b--c");
	VA_TEST_TRUE(t, va_str_replace_all(&b, VA_STR_LIT("--"), VA_STR_LIT("")));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "abc");
	VA_TEST_TRUE(t, va_str_pad_right(&b, 6, '.'));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "abc...");
	VA_TEST_TRUE(t, va_str_pad_right(&b, 2, '.')); /* already wider: unchanged */
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "abc...");
	va_str_builder_free(&b);
}

static void
test_robust_against_misuse(va_test_t *t)
{
	VA_TEST_FALSE(t, va_str_append(NULL, VA_STR_LIT("x")));
	VA_TEST_FALSE(t, va_str_append_cstr(NULL, "x"));
	VA_TEST_FALSE(t, va_str_appendf(NULL, "x"));
	va_str_builder_t b = va_str_builder();
	VA_TEST_TRUE(t, va_str_append(&b, VA_STR_LIT("")));
	VA_TEST_FALSE(t, va_str_append(&b, (va_str_t){NULL, 3}));
	VA_TEST_TRUE(t, va_str_replace_all(&b, VA_STR_LIT("a"), VA_STR_LIT("b"))); /* empty builder */
	va_str_builder_free(&b);
	va_str_builder_free(NULL);
	VA_TEST_FALSE(t, va_str_reserve(&b, SIZE_MAX)); /* overflow is refused, not wrapped */
}

static void
test_empty_and_oversized_needles(va_test_t *t)
{
	va_str_t s = VA_STR_LIT("hello");
	va_str_t empty = VA_STR_LIT("");
	va_str_t long_needle = VA_STR_LIT("hello world");
	VA_TEST_TRUE(t, va_str_starts_with(s, empty));
	VA_TEST_TRUE(t, va_str_ends_with(s, empty));
	VA_TEST_INT_EQ(t, va_str_index_of(s, empty), 0);
	VA_TEST_INT_EQ(t, va_str_last_index_of(s, empty), 5);
	VA_TEST_INT_EQ(t, va_str_index_of(s, long_needle), -1);
	VA_TEST_INT_EQ(t, va_str_last_index_of(s, long_needle), -1);
	VA_TEST_INT_EQ(t, va_str_count(s, empty), 0);
	VA_TEST_INT_EQ(t, va_str_count(s, long_needle), 0);
	VA_TEST_TRUE(t, va_str_eq(va_str_slice(s, 9, 20), empty)); /* start past the end clamps */
	bool b = true;
	VA_TEST_FALSE(t, va_str_parse_i32(VA_STR_LIT("3000000000"), &(int32_t){0})); /* fits long, not int32 */
	VA_TEST_TRUE(t, va_str_parse_bool(VA_STR_LIT("true"), &b));
}

static void
test_null_arguments_are_refused(va_test_t *t)
{
	va_str_t tok;
	va_str_t rest = VA_STR_LIT("a,b");
	va_str_t pieces[2];
	VA_TEST_FALSE(t, va_str_split_next(NULL, ',', &tok));
	VA_TEST_FALSE(t, va_str_split_next(&rest, ',', NULL));
	VA_TEST_INT_EQ(t, va_str_split(rest, ',', NULL, 2), 0);
	VA_TEST_INT_EQ(t, va_str_split(rest, ',', pieces, 0), 0);

	va_str_builder_t b = va_str_builder();
	VA_TEST_FALSE(t, va_str_reserve(NULL, 1));
	VA_TEST_FALSE(t, va_str_append_char(NULL, 'x'));
	VA_TEST_FALSE(t, va_str_append_repeat(NULL, 'x', 3));
	VA_TEST_TRUE(t, va_str_append_repeat(&b, 'x', 0)); /* nothing to add */
	VA_TEST_TRUE(t, va_str_append_cstr(&b, NULL));
	VA_TEST_FALSE(t, va_str_appendf(&b, NULL));
	VA_TEST_FALSE(t, va_str_join(NULL, pieces, 2, VA_STR_LIT(",")));
	VA_TEST_TRUE(t, va_str_join(&b, NULL, 2, VA_STR_LIT(","))); /* nothing to join */
	VA_TEST_FALSE(t, va_str_append_hex(NULL, "ab", 2));
	VA_TEST_FALSE(t, va_str_append_json_escaped(NULL, VA_STR_LIT("x")));
	VA_TEST_FALSE(t, va_str_append_unescaped(NULL, VA_STR_LIT("x")));
	VA_TEST_FALSE(t, va_str_replace_all(NULL, VA_STR_LIT("a"), VA_STR_LIT("b")));
	VA_TEST_FALSE(t, va_str_replace_all(&b, VA_STR_LIT(""), VA_STR_LIT("b"))); /* empty pattern */
	VA_TEST_STR_EQ(t, va_str_cstr(NULL), "");

	/* transforms on a builder with no buffer, or nothing worth changing, do nothing */
	va_str_to_upper(NULL);
	va_str_to_lower(NULL);
	va_str_reverse(NULL);
	va_str_to_upper(&b);
	va_str_to_lower(&b);
	va_str_reverse(&b);
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "");
	va_str_builder_free(&b);
}

static void
test_replace_all_without_a_match_keeps_the_text(va_test_t *t)
{
	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("abc"));
	VA_TEST_TRUE(t, va_str_replace_all(&b, VA_STR_LIT("zz"), VA_STR_LIT("y")));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "abc");
	va_str_builder_free(&b);
}

static void
test_join_with_empty_separator_and_json_controls(va_test_t *t)
{
	const va_str_t parts[] = {VA_STR_LIT("a"), VA_STR_LIT("b")};
	va_str_builder_t b = va_str_builder();
	VA_TEST_TRUE(t, va_str_join(&b, parts, 2, VA_STR_LIT("")));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "ab");
	va_str_builder_reset(&b);
	VA_TEST_TRUE(t, va_str_append_json_escaped(&b, VA_STR_LIT("\b\f\r\t\n\x01")));
	VA_TEST_STR_EQ(t, va_str_cstr(&b), "\\b\\f\\r\\t\\n\\u0001");
	va_str_builder_free(&b);
}

static void
test_unescape_rejects_malformed_input(va_test_t *t)
{
	va_str_builder_t b = va_str_builder();
	VA_TEST_FALSE(t, va_str_append_unescaped(&b, VA_STR_LIT("trailing backslash\\")));
	VA_TEST_FALSE(t, va_str_append_unescaped(&b, VA_STR_LIT("\\q")));	/* unknown escape */
	VA_TEST_FALSE(t, va_str_append_unescaped(&b, VA_STR_LIT("\\x4")));	/* short hex escape */
	VA_TEST_FALSE(t, va_str_append_unescaped(&b, VA_STR_LIT("\\xZZ"))); /* not hex */
	va_str_builder_free(&b);
}

int
main(void)
{
	const va_test_case_t tests[] = {
		VA_TEST_CASE(test_view_construction),
		VA_TEST_CASE(test_compare),
		VA_TEST_CASE(test_search),
		VA_TEST_CASE(test_trim_slice_strip),
		VA_TEST_CASE(test_split_and_tokens),
		VA_TEST_CASE(test_parse_numbers),
		VA_TEST_CASE(test_parse_float_ignores_locale),
		VA_TEST_CASE(test_builder_append),
		VA_TEST_CASE(test_builder_transforms),
		VA_TEST_CASE(test_robust_against_misuse),
		VA_TEST_CASE(test_empty_and_oversized_needles),
		VA_TEST_CASE(test_null_arguments_are_refused),
		VA_TEST_CASE(test_replace_all_without_a_match_keeps_the_text),
		VA_TEST_CASE(test_join_with_empty_separator_and_json_controls),
		VA_TEST_CASE(test_unescape_rejects_malformed_input),
	};
	return VA_TEST_RUN(tests);
}
