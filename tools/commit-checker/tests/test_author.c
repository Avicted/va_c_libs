// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "author.h"

/* cmocka requires these, in this order, before its own header. */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

struct sigcase
{
	const char *status;
	int expected;
};

struct matchcase
{
	const char *pattern;
	const char *value;
	int expected;
};

#define CASES(fn, array) fn(array, sizeof(array) / sizeof((array)[0]))

static void
run_sig_cases(const struct sigcase *cases, size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		int actual = signature_is_good(cases[i].status);
		if (actual != cases[i].expected)
		{
			fail_msg("signature_is_good(\"%s\") = %d, expected %d", cases[i].status, actual, cases[i].expected);
		}
	}
}

static void
run_match_cases(const struct matchcase *cases, size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		regex_t re;
		if (regcomp(&re, cases[i].pattern, REG_EXTENDED | REG_NOSUB) != 0)
		{
			fail_msg("could not compile pattern \"%s\"", cases[i].pattern);
		}

		int actual = author_matches(&re, cases[i].value);
		regfree(&re);

		if (actual != cases[i].expected)
		{
			fail_msg("author_matches(/%s/, \"%s\") = %d, expected %d", cases[i].pattern, cases[i].value, actual,
					 cases[i].expected);
		}
	}
}

/* Only a good *trusted* signature passes. */
static void
test_good_signature_accepted(void **state)
{
	(void)state;
	static const struct sigcase cases[] = {{"G", 1}};
	CASES(run_sig_cases, cases);
}

/* U, X, Y and R are signed but not trusted, B is bad, E cannot be checked and
 * N is unsigned: none of them is a commit whose author is proven. */
static void
test_other_statuses_rejected(void **state)
{
	(void)state;
	static const struct sigcase cases[] = {
		{"B", 0}, {"U", 0}, {"X", 0}, {"Y", 0}, {"R", 0}, {"E", 0}, {"N", 0},
	};
	CASES(run_sig_cases, cases);
}

static void
test_non_status_values_rejected(void **state)
{
	(void)state;
	static const struct sigcase cases[] = {
		{"", 0},
		{"g", 0},
		{"GOOD", 0},
	};
	CASES(run_sig_cases, cases);
}

/* Unanchored patterns match anywhere in the value: this is POSIX regexec's
 * behaviour and the reason the usage text tells the user to anchor. */
static void
test_unanchored_patterns_match_anywhere(void **state)
{
	(void)state;
	static const struct matchcase cases[] = {
		{"@example\\.com", "dev@example.com", 1},
		{"@example\\.com", "dev@example.com.evil.net", 1},
		{"example", "dev@example.com", 1},
		{"@other\\.com", "dev@example.com", 0},
	};
	CASES(run_match_cases, cases);
}

static void
test_anchors_constrain_the_whole_value(void **state)
{
	(void)state;
	static const struct matchcase cases[] = {
		{"@example\\.com$", "dev@example.com", 1},
		{"@example\\.com$", "dev@example.com.evil.net", 0},
		{"^dev@example\\.com$", "dev@example.com", 1},
		{"^dev@example\\.com$", "other@example.com", 0},
	};
	CASES(run_match_cases, cases);
}

static void
test_extended_regex_constructs_available(void **state)
{
	(void)state;
	static const struct matchcase cases[] = {
		{"^(dev|ops)@example\\.com$", "ops@example.com", 1},
		{"^(dev|ops)@example\\.com$", "qa@example.com", 0},
		{"^[A-Z][a-z]+ [A-Z][a-z]+$", "Ada Lovelace", 1},
		{"^[A-Z][a-z]+ [A-Z][a-z]+$", "ada lovelace", 0},
	};
	CASES(run_match_cases, cases);
}

static void
test_empty_value_does_not_match_anchored_pattern(void **state)
{
	(void)state;
	static const struct matchcase cases[] = {
		{"^.+$", "", 0},
		{"^.+$", "Ada", 1},
	};
	CASES(run_match_cases, cases);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_good_signature_accepted),
		cmocka_unit_test(test_other_statuses_rejected),
		cmocka_unit_test(test_non_status_values_rejected),
		cmocka_unit_test(test_unanchored_patterns_match_anywhere),
		cmocka_unit_test(test_anchors_constrain_the_whole_value),
		cmocka_unit_test(test_extended_regex_constructs_available),
		cmocka_unit_test(test_empty_value_does_not_match_anchored_pattern),
	};

	return cmocka_run_group_tests_name("author", tests, NULL, NULL);
}
