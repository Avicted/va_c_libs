// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "options.h"

/* cmocka requires these, in this order, before its own header. */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include "capture.h"
#include "report.h"

#include <string.h>

static char out[8192];
static char err[8192];

static int
setup(void **state)
{
	(void)state;
	report_set_colors(0, 0);
	out[0] = '\0';
	err[0] = '\0';
	return 0;
}

#define ARGV(...) ((const char *[]){"check_commits", __VA_ARGS__})

/* parse_args prints straight to stdout/stderr, so every call is captured. The
 * capture is closed before anything is asserted: a failing assertion longjmps,
 * and the descriptors must be back by then. */
static enum parse_result
run_parse(const char **argv, int argc, struct check_config *cfg, const char **path)
{
	struct capture cap;

	capture_begin(&cap);
	enum parse_result result = parse_args(argc, argv, cfg, path);
	capture_end(&cap, out, sizeof(out), err, sizeof(err));
	return result;
}

/* --- flag_value ------------------------------------------------------------*/

static void
test_flag_value_extracts_the_value(void **state)
{
	(void)state;
	assert_string_equal(flag_value("--author-name=^Ada", "--author-name"), "^Ada");
	/* An empty value is a value: it is a regex matching everything, not a
	 * missing argument. */
	assert_string_equal(flag_value("--author-name=", "--author-name"), "");
}

static void
test_flag_value_rejects_non_matches(void **state)
{
	(void)state;
	/* No '=' at all, a different flag, and a flag that merely shares a prefix. */
	assert_null(flag_value("--author-name", "--author-name"));
	assert_null(flag_value("--author-email=x", "--author-name"));
	assert_null(flag_value("--author-names=x", "--author-name"));
}

/* --- help and version ------------------------------------------------------*/

static void
test_help_prints_usage_on_stdout(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--help");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_DONE);
	assert_non_null(strstr(out, "usage:"));
	assert_non_null(strstr(out, "--require-signed"));
	/* The types belong in the help, not only in a failure. */
	assert_non_null(strstr(out, "Valid types are: feat, fix,"));
	assert_string_equal(err, "");
}

static void
test_short_help_is_the_same(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("-h");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_DONE);
	assert_non_null(strstr(out, "usage:"));
}

static void
test_version_prints_the_version(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("-V");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_DONE);
	assert_non_null(strstr(out, "check_commits "));
}

/* --help must win wherever it appears, or a user asking for help after typing
 * a flag gets an error instead. */
static void
test_help_wins_after_a_valid_flag(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-name=^Ada", "--help");

	enum parse_result r = run_parse(argv, 3, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_DONE);
	assert_non_null(strstr(out, "usage:"));
}

/* --- the author flags ------------------------------------------------------*/

static void
test_author_name_flag_sets_the_pattern(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-name=^Ada ");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	int enabled = author_checks_enabled(&cfg);
	int have_name = cfg.have_name;
	const char *pattern = cfg.name_pattern;
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_int_equal(have_name, 1);
	assert_string_equal(pattern, "^Ada ");
	assert_int_equal(enabled, 1);
}

static void
test_author_email_flag_sets_the_pattern(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-email=@example\\.com$");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	int have_email = cfg.have_email;
	const char *pattern = cfg.email_pattern;
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_int_equal(have_email, 1);
	assert_string_equal(pattern, "@example\\.com$");
}

static void
test_require_signed_flag(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--require-signed");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	int require_signed = cfg.require_signed;
	int enabled = author_checks_enabled(&cfg);
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_int_equal(require_signed, 1);
	assert_int_equal(enabled, 1);
}

/* The default is exactly the conventional-commit check: no author flag, no
 * author checking, and the plain stdin record. */
static void
test_no_flags_leaves_author_checks_off(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV((const char *)NULL);

	enum parse_result r = run_parse(argv, 1, &cfg, &path);
	int enabled = author_checks_enabled(&cfg);
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_int_equal(enabled, 0);
	assert_null(path);
}

static void
test_all_three_flags_together(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-name=^Ada", "--author-email=@example\\.com$", "--require-signed");

	enum parse_result r = run_parse(argv, 4, &cfg, &path);
	int all = cfg.have_name && cfg.have_email && cfg.require_signed;
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_int_equal(all, 1);
}

/* --- paths -----------------------------------------------------------------*/

static void
test_positional_argument_is_the_message_file(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("/tmp/COMMIT_EDITMSG");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_string_equal(path, "/tmp/COMMIT_EDITMSG");
}

static void
test_two_paths_rejected(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("a", "b");

	enum parse_result r = run_parse(argv, 3, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_ERROR);
	assert_non_null(strstr(err, "usage:"));
}

static void
test_unknown_flag_rejected(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--nope");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_ERROR);
	/* Usage goes to stderr when it is a complaint, not a request. */
	assert_non_null(strstr(err, "usage:"));
	assert_string_equal(out, "");
}

/* --- rejected configurations -----------------------------------------------*/

static void
test_invalid_regex_reports_the_flag(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-name=[");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_ERROR);
	assert_non_null(strstr(err, "Invalid regex for --author-name"));
}

static void
test_invalid_email_regex_reports_the_flag(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-email=(unclosed");

	enum parse_result r = run_parse(argv, 2, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_ERROR);
	assert_non_null(strstr(err, "Invalid regex for --author-email"));
}

/* A message file carries no author identity. Failing beats passing silently,
 * which would look like the checks ran. */
static void
test_author_checks_with_a_message_file_rejected(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--require-signed", "/tmp/COMMIT_EDITMSG");

	enum parse_result r = run_parse(argv, 3, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_ERROR);
	assert_non_null(strstr(err, "Author checks need the batch stdin record"));
}

/* The order must not matter: the guard is a property of the final argument
 * set, not of where the path appeared. */
static void
test_message_file_before_author_flag_also_rejected(void **state)
{
	(void)state;
	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("/tmp/COMMIT_EDITMSG", "--author-name=^Ada");

	enum parse_result r = run_parse(argv, 3, &cfg, &path);
	config_free(&cfg);

	assert_int_equal(r, OPTS_ERROR);
	assert_non_null(strstr(err, "Author checks need the batch stdin record"));
}

/* --- the syntax hint -------------------------------------------------------*/

static void
test_syntax_hint_names_the_types(void **state)
{
	(void)state;
	struct capture cap;

	capture_begin(&cap);
	print_syntax_hint(stderr);
	capture_end(&cap, out, sizeof(out), err, sizeof(err));

	assert_non_null(strstr(err, "Commit syntax must be"));
	assert_non_null(strstr(err, "are optional"));
	assert_non_null(strstr(err, "Valid types are: feat, fix,"));
	/* Every advertised type, comma-separated, ending with a newline. */
	assert_non_null(strstr(err, "revert\n"));
}

/* --- config_free -----------------------------------------------------------*/

/* Called on every exit path, including the ones where nothing was compiled, so
 * it has to tolerate a zeroed config and a second call. detect_leaks in
 * `make test-asan` is the other half of this check. */
static void
test_config_free_is_safe_to_repeat(void **state)
{
	(void)state;
	struct check_config zeroed = {0};
	config_free(&zeroed);

	struct check_config cfg = {0};
	const char *path = NULL;
	const char **argv = ARGV("--author-name=^Ada", "--author-email=@example\\.com$");

	enum parse_result r = run_parse(argv, 3, &cfg, &path);
	config_free(&cfg);
	config_free(&cfg);

	assert_int_equal(r, OPTS_RUN);
	assert_int_equal(cfg.have_name, 0);
	assert_int_equal(cfg.have_email, 0);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test_setup(test_flag_value_extracts_the_value, setup),
		cmocka_unit_test_setup(test_flag_value_rejects_non_matches, setup),
		cmocka_unit_test_setup(test_help_prints_usage_on_stdout, setup),
		cmocka_unit_test_setup(test_short_help_is_the_same, setup),
		cmocka_unit_test_setup(test_version_prints_the_version, setup),
		cmocka_unit_test_setup(test_help_wins_after_a_valid_flag, setup),
		cmocka_unit_test_setup(test_author_name_flag_sets_the_pattern, setup),
		cmocka_unit_test_setup(test_author_email_flag_sets_the_pattern, setup),
		cmocka_unit_test_setup(test_require_signed_flag, setup),
		cmocka_unit_test_setup(test_no_flags_leaves_author_checks_off, setup),
		cmocka_unit_test_setup(test_all_three_flags_together, setup),
		cmocka_unit_test_setup(test_positional_argument_is_the_message_file, setup),
		cmocka_unit_test_setup(test_two_paths_rejected, setup),
		cmocka_unit_test_setup(test_unknown_flag_rejected, setup),
		cmocka_unit_test_setup(test_invalid_regex_reports_the_flag, setup),
		cmocka_unit_test_setup(test_invalid_email_regex_reports_the_flag, setup),
		cmocka_unit_test_setup(test_author_checks_with_a_message_file_rejected, setup),
		cmocka_unit_test_setup(test_message_file_before_author_flag_also_rejected, setup),
		cmocka_unit_test_setup(test_syntax_hint_names_the_types, setup),
		cmocka_unit_test_setup(test_config_free_is_safe_to_repeat, setup),
	};

	return cmocka_run_group_tests_name("options", tests, NULL, NULL);
}
