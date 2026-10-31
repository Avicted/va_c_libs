// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "conventional.h"

/* cmocka requires these, in this order, before its own header. */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include <stdio.h>

struct testcase
{
	const char *msg;
	int expected;
};

#define CASES(array) run_cases(array, sizeof(array) / sizeof((array)[0]))

/* fail_msg aborts the current test, so the tables are grouped by theme and each
 * theme is its own test: a single regression cannot hide the rest of the suite,
 * and the report names the theme that broke. */
static void
run_cases(const struct testcase *cases, size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		int actual = is_conventional(cases[i].msg);
		if (actual != cases[i].expected)
		{
			fail_msg("is_conventional(\"%s\") = %d, expected %d", cases[i].msg, actual, cases[i].expected);
		}
	}
}

static void
test_every_accepted_type(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"feat: add thing", 1},		  {"fix: correct thing", 1},	  {"docs: document thing", 1},
		{"style: reformat thing", 1}, {"refactor: reshape thing", 1}, {"perf: speed up thing", 1},
		{"test: cover thing", 1},	  {"build: bump thing", 1},		  {"ci: wire thing", 1},
		{"chore: tidy thing", 1},	  {"revert: undo thing", 1},
	};
	CASES(cases);
}

/* conventional_types is what the usage text prints, so it must list exactly the
 * types the parser accepts: a type listed but rejected is what this catches. */
static void
test_advertised_types_are_accepted(void **state)
{
	(void)state;
	const char **types = conventional_types();

	assert_non_null(types);
	for (int i = 0; types[i] != NULL; i++)
	{
		char subject[64];
		snprintf(subject, sizeof(subject), "%s: add thing", types[i]);
		if (!is_conventional(subject))
		{
			fail_msg("type \"%s\" is advertised but rejected", types[i]);
		}
	}
}

static void
test_scopes_and_breaking_markers(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"feat(parser): add thing", 1},
		{"feat!: drop thing", 1},
		{"feat(parser)!: drop thing", 1},
		{"fix(a-b/c): handle thing", 1},
	};
	CASES(cases);
}

static void
test_git_generated_subjects_pass_through(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"Merge branch 'main' into topic", 1}, {"fixup! feat: add thing", 1}, {"fixup! bad commit message", 1},
		{"squash! feat: add thing", 1},		   {"fixup!no space", 0},		  {"Merged branch", 0},
	};
	CASES(cases);
}

static void
test_unknown_type_rejected(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"feature: add thing", 0}, {"Feat: add thing", 0},	  {": add thing", 0},
		{"123: add thing", 0},	   {"bad commit message", 0},
	};
	CASES(cases);
}

static void
test_malformed_scope_rejected(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"feat(: add thing", 0},
		{"feat(): add thing", 0},
		{"feat(parser: add thing", 0},
	};
	CASES(cases);
}

static void
test_malformed_separator_rejected(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"feat add thing", 0},
		{"feat:add thing", 0},
		{"feat!add thing", 0},
		{"feat(parser) add thing", 0},
	};
	CASES(cases);
}

static void
test_empty_description_rejected(void **state)
{
	(void)state;
	static const struct testcase cases[] = {
		{"feat: ", 0},
		{"feat:", 0},
		{"feat(parser)!: ", 0},
		{"", 0},
	};
	CASES(cases);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_every_accepted_type),			 cmocka_unit_test(test_advertised_types_are_accepted),
		cmocka_unit_test(test_scopes_and_breaking_markers),	 cmocka_unit_test(test_git_generated_subjects_pass_through),
		cmocka_unit_test(test_unknown_type_rejected),		 cmocka_unit_test(test_malformed_scope_rejected),
		cmocka_unit_test(test_malformed_separator_rejected), cmocka_unit_test(test_empty_description_rejected),
	};

	return cmocka_run_group_tests_name("conventional", tests, NULL, NULL);
}
