// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Tests of the harness itself. It cannot test itself with itself, so this file uses plain checks:
 * inner suites (some passing, some failing on purpose) run with their report captured. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static char captured[8192];
static size_t captured_len;

static void
capture(const char *fmt, ...) __attribute__((format(printf, 1, 2)));

static void
capture(const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(captured + captured_len, sizeof captured - captured_len, fmt, ap);
	va_end(ap);
	if (n > 0 && captured_len + (size_t)n < sizeof captured)
	{
		captured_len += (size_t)n;
	}
}

#define VA_TEST_PRINTF capture
#define VA_TEST_IMPLEMENTATION
#include "va_test.h"

#define CHECK(name, cond)                                                                                              \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(cond))                                                                                                   \
		{                                                                                                              \
			printf("%-32s failed (line %d)\n", name, __LINE__);                                                        \
			return -1;                                                                                                 \
		}                                                                                                              \
	} while (0)

static void
reset_capture(void)
{
	captured[0] = '\0';
	captured_len = 0;
}

static int
has(const char *needle)
{
	return strstr(captured, needle) != NULL;
}

static void
pass_all(va_test_t *t)
{
	int x = 3;
	int *p = &x;
	VA_TEST_TRUE(t, x == 3);
	VA_TEST_FALSE(t, x == 4);
	VA_TEST_INT_EQ(t, x, 3);
	VA_TEST_PTR_EQ(t, p, &x);
	VA_TEST_NULL(t, NULL);
	VA_TEST_NOT_NULL(t, p);
	VA_TEST_STR_EQ(t, "ab", "ab");
	VA_TEST_STR_EQ(t, NULL, NULL);
	VA_TEST_MEM_EQ(t, "abc", "abc", 3);
	VA_TEST_MEM_EQ(t, NULL, NULL, 0);
}

static void
fail_true(va_test_t *t)
{
	VA_TEST_TRUE(t, 1 == 2);
}
static void
fail_false(va_test_t *t)
{
	VA_TEST_FALSE(t, 1 == 1);
}
static void
fail_int(va_test_t *t)
{
	VA_TEST_INT_EQ(t, 7, 9);
}
static void
fail_ptr(va_test_t *t)
{
	int a;
	int b;
	VA_TEST_PTR_EQ(t, &a, &b);
}
static void
fail_null(va_test_t *t)
{
	int a;
	VA_TEST_NULL(t, &a);
}
static void
fail_not_null(va_test_t *t)
{
	VA_TEST_NOT_NULL(t, NULL);
}
static void
fail_str(va_test_t *t)
{
	VA_TEST_STR_EQ(t, "abc", "abd");
}
static void
fail_str_null(va_test_t *t)
{
	VA_TEST_STR_EQ(t, "abc", NULL);
}
static void
fail_mem(va_test_t *t)
{
	VA_TEST_MEM_EQ(t, "abcd", "abXd", 4);
}
static void
fail_mem_null(va_test_t *t)
{
	VA_TEST_MEM_EQ(t, NULL, "a", 1);
}

static void
helper_that_fails(va_test_t *t)
{
	VA_TEST_INT_EQ(t, 1, 2);
}

static void
fail_in_helper(va_test_t *t)
{
	helper_that_fails(t);
}

static void
stops_at_first_failure(va_test_t *t)
{
	VA_TEST_TRUE(t, 0);
	VA_TEST_TRUE(t, 1); /* never reached */
}

static int
run_one(void (*fn)(va_test_t *))
{
	const va_test_case_t c[] = {{"one", fn}};
	reset_capture();
	return VA_TEST_RUN(c);
}

static int
test_passing_suite(void)
{
	CHECK("all assertions pass", run_one(pass_all) == 0);
	CHECK("reports ok", has("[       OK ] one (10 checks)") && has("1 tests, 1 passed, 0 failed"));
	return 0;
}

static int
test_each_assertion_fails(void)
{
	static const struct
	{
		void (*fn)(va_test_t *);
		const char *expect;
	} t[] = {
		{fail_true, "expected true: 1 == 2"},
		{fail_false, "expected false: 1 == 1"},
		{fail_int, "7 == 9: 7 != 9"},
		{fail_ptr, "&a == &b"},
		{fail_null, "expected NULL: &a"},
		{fail_not_null, "expected non-NULL: NULL"},
		{fail_str, "\"abc\" != \"abd\""},
		{fail_str_null, "\"abc\" != \"(null)\""},
		{fail_mem, "differ at byte 2 (0x63 != 0x58)"},
		{fail_mem_null, "NULL buffer"},
		{fail_in_helper, "1 == 2: 1 != 2"},
	};
	for (size_t i = 0; i < sizeof t / sizeof t[0]; i++)
	{
		CHECK("case fails", run_one(t[i].fn) == 1);
		CHECK("message", has(t[i].expect));
		CHECK("location", has("test_va_test.c:"));
		CHECK("marked failed", has("[  FAILED  ] one") && has("1 tests, 0 passed, 1 failed"));
	}
	return 0;
}

static int
test_return_stops_the_test(void)
{
	run_one(stops_at_first_failure);
	CHECK("one failure only", has("expected true: 0") && !has("expected true: 1"));
	return 0;
}

static int
test_mixed_suite_and_counts(void)
{
	const va_test_case_t c[] = {VA_TEST_CASE(pass_all), VA_TEST_CASE(fail_int), VA_TEST_CASE(pass_all)};
	reset_capture();
	CHECK("fails overall", VA_TEST_RUN(c) == 1);
	CHECK("names printed", has("[ RUN      ] pass_all") && has("[ RUN      ] fail_int"));
	CHECK("summary", has("3 tests, 2 passed, 1 failed"));

	reset_capture();
	CHECK("empty list passes", va_test_run(c, 0) == 0);
	CHECK("empty summary", has("0 tests, 0 passed, 0 failed"));
	return 0;
}

static int
test_fail_with_null_context(void)
{
	reset_capture();
	va_test_fail(NULL, "f.c", 7, "boom %d", 5);
	CHECK("printed", has("f.c:7: boom 5"));
	return 0;
}

static int
test_version(void)
{
	CHECK("version", strcmp(VA_TEST_VERSION, "0.1.0") == 0 && VA_TEST_VERSION_MAJOR == 0 &&
						 VA_TEST_VERSION_MINOR == 1 && VA_TEST_VERSION_PATCH == 0);
	return 0;
}

int
main(void)
{
	int (*tests[])(void) = {test_passing_suite,			 test_each_assertion_fails,	  test_return_stops_the_test,
							test_mixed_suite_and_counts, test_fail_with_null_context, test_version};
	int errors = 0;
	for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
	{
		errors += tests[i]() != 0;
	}
	printf("va_test: %zu tests, %d failed\n", sizeof tests / sizeof tests[0], errors);
	return errors != 0;
}
