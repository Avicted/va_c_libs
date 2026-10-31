// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "report.h"

/* cmocka requires these, in this order, before its own header. */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include "capture.h"

#include <stdlib.h>
#include <string.h>

static char out[4096];
static char err[4096];

/* Colours off by default: a test asserting on text should not have to skip
 * escape codes. The tests that care turn them on explicitly. */
static int
setup(void **state)
{
	(void)state;
	report_set_colors(0, 0);
	return 0;
}

static void
test_ok_goes_to_stdout(void **state)
{
	(void)state;
	struct capture cap;

	capture_begin(&cap);
	report_ok("%sfeat: add thing\n", "[abc1234] ");
	capture_end(&cap, out, sizeof(out), err, sizeof(err));

	assert_string_equal(out, "[OK] [abc1234] feat: add thing\n");
	assert_string_equal(err, "");
}

/* Diagnostics stay off stdout so a caller can keep the verdict stream clean
 * while still seeing the errors, or the other way round. */
static void
test_error_goes_to_stderr(void **state)
{
	(void)state;
	struct capture cap;

	capture_begin(&cap);
	report_error("Non-conventional commit: \"%s\"\n", "bad subject");
	capture_end(&cap, out, sizeof(out), err, sizeof(err));

	assert_string_equal(out, "");
	assert_string_equal(err, "[ERROR] Non-conventional commit: \"bad subject\"\n");
}

static void
test_warn_goes_to_stderr(void **state)
{
	(void)state;
	struct capture cap;

	capture_begin(&cap);
	report_warn("No commits on stdin to inspect.\n");
	capture_end(&cap, out, sizeof(out), err, sizeof(err));

	assert_string_equal(out, "");
	assert_string_equal(err, "[WARN] No commits on stdin to inspect.\n");
}

/* The colouring is per stream, so the two decisions must be independent: this
 * is what lets `prog >file` keep colour on the errors it still shows. */
static void
test_colors_are_per_stream(void **state)
{
	(void)state;
	struct capture cap;

	report_set_colors(0, 1);
	capture_begin(&cap);
	report_ok("clean\n");
	report_error("broken\n");
	capture_end(&cap, out, sizeof(out), err, sizeof(err));
	report_set_colors(0, 0);

	assert_string_equal(out, "[OK] clean\n");
	assert_string_equal(err, "\033[31m[ERROR]\033[0m broken\n");
}

static void
test_colors_wrap_only_the_tag(void **state)
{
	(void)state;
	struct capture cap;

	report_set_colors(1, 1);
	capture_begin(&cap);
	report_ok("clean\n");
	report_warn("careful\n");
	capture_end(&cap, out, sizeof(out), err, sizeof(err));
	report_set_colors(0, 0);

	assert_string_equal(out, "\033[32m[OK]\033[0m clean\n");
	assert_string_equal(err, "\033[33m[WARN]\033[0m careful\n");
}

/* NO_COLOR is honoured regardless of the stream: the tests run without a tty,
 * where the detection must land on "no colour" anyway. */
static void
test_init_leaves_colors_off_without_a_tty(void **state)
{
	(void)state;
	struct capture cap;

	report_set_colors(1, 1);
	setenv("NO_COLOR", "1", 1);
	report_init();
	capture_begin(&cap);
	report_ok("clean\n");
	report_error("broken\n");
	capture_end(&cap, out, sizeof(out), err, sizeof(err));
	unsetenv("NO_COLOR");

	assert_string_equal(out, "[OK] clean\n");
	assert_string_equal(err, "[ERROR] broken\n");
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test_setup(test_ok_goes_to_stdout, setup),
		cmocka_unit_test_setup(test_error_goes_to_stderr, setup),
		cmocka_unit_test_setup(test_warn_goes_to_stderr, setup),
		cmocka_unit_test_setup(test_colors_are_per_stream, setup),
		cmocka_unit_test_setup(test_colors_wrap_only_the_tag, setup),
		cmocka_unit_test_setup(test_init_leaves_colors_off_without_a_tty, setup),
	};

	return cmocka_run_group_tests_name("report", tests, NULL, NULL);
}
