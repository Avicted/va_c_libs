// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "check.h"

/* cmocka requires these, in this order, before its own header. */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include "capture.h"
#include "report.h"

#include <stdlib.h>
#include <string.h>
#include <unistd.h>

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

/* A config with the given patterns compiled. NULL leaves that check off. */
static struct check_config
config_of(const char *name, const char *email, int require_signed)
{
	struct check_config cfg = {0};

	if (name != NULL)
	{
		assert_int_equal(regcomp(&cfg.name_re, name, REG_EXTENDED | REG_NOSUB), 0);
		cfg.have_name = 1;
		cfg.name_pattern = name;
	}
	if (email != NULL)
	{
		assert_int_equal(regcomp(&cfg.email_re, email, REG_EXTENDED | REG_NOSUB), 0);
		cfg.have_email = 1;
		cfg.email_pattern = email;
	}
	cfg.require_signed = require_signed;
	return cfg;
}

static struct commit
commit_of(const char *subject)
{
	struct commit c = {0};
	c.hash = "[abc1234] ";
	c.name = "Ada Lovelace";
	c.email = "ada@example.com";
	c.sig = "G";
	c.subject = subject;
	return c;
}

/* Runs one of the check_* entry points with stdout and stderr captured. The
 * capture is closed before any assertion, since a failing one longjmps. */
#define RUN_CAPTURED(result_var, call)                                                                                 \
	do                                                                                                                 \
	{                                                                                                                  \
		struct capture cap_;                                                                                           \
		capture_begin(&cap_);                                                                                          \
		(result_var) = (call);                                                                                         \
		capture_end(&cap_, out, sizeof(out), err, sizeof(err));                                                        \
	} while (0)

/* --- check_commit ----------------------------------------------------------*/

static void
test_clean_commit_reports_ok(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	struct commit c = commit_of("feat: add thing");
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, 0);
	assert_string_equal(out, "[OK] [abc1234] feat: add thing\n");
	assert_string_equal(err, "");
}

static void
test_bad_subject_is_a_syntax_failure(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	struct commit c = commit_of("bad commit message");
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_non_null(strstr(err, "Non-conventional commit"));
	/* No verdict on stdout: a commit is either OK or reported, never both. */
	assert_string_equal(out, "");
}

/* The distinction that matters: an author failure must not set FAIL_SYNTAX,
 * because that is what would print the syntax hint for a perfectly good
 * subject. */
static void
test_name_mismatch_is_an_author_failure_only(void **state)
{
	(void)state;
	struct check_config cfg = config_of("^Grace ", NULL, 0);
	struct commit c = commit_of("feat: add thing");
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_AUTHOR);
	assert_non_null(strstr(err, "Author name does not match /^Grace /"));
	assert_non_null(strstr(err, "Ada Lovelace"));
}

static void
test_email_mismatch_is_an_author_failure_only(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, "@other\\.com$", 0);
	struct commit c = commit_of("feat: add thing");
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_AUTHOR);
	assert_non_null(strstr(err, "Author email does not match"));
}

static void
test_matching_author_passes(void **state)
{
	(void)state;
	struct check_config cfg = config_of("^Ada ", "@example\\.com$", 1);
	struct commit c = commit_of("feat: add thing");
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, 0);
	assert_non_null(strstr(out, "[OK]"));
}

static void
test_unsigned_commit_rejected(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 1);
	struct commit c = commit_of("feat: add thing");
	c.sig = "N";
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_AUTHOR);
	assert_non_null(strstr(err, "no good, trusted signature"));
	/* The raw status is quoted, so the user can tell N from B or U. */
	assert_non_null(strstr(err, "= N"));
}

/* Signed but untrusted is still a failure: the point of the check is a proven
 * author, not the presence of a signature. */
static void
test_untrusted_signature_rejected(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 1);
	struct commit c = commit_of("feat: add thing");
	c.sig = "U";
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_AUTHOR);
}

/* One pass reports every problem, rather than making the user fix them one
 * commit at a time. */
static void
test_every_failing_check_reports(void **state)
{
	(void)state;
	struct check_config cfg = config_of("^Grace ", "@example\\.com$", 1);
	struct commit c = commit_of("bad commit message");
	c.email = "ada@evil.net";
	c.sig = "N";
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX | FAIL_AUTHOR);
	assert_non_null(strstr(err, "Non-conventional commit"));
	assert_non_null(strstr(err, "Author name does not match"));
	assert_non_null(strstr(err, "Author email does not match"));
	assert_non_null(strstr(err, "no good, trusted signature"));
}

/* In commit-msg mode there is no hash, and the message must read cleanly
 * without a stray empty prefix. */
static void
test_missing_hash_is_omitted(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	struct commit c = {.subject = "feat: add thing"};
	int failed;

	RUN_CAPTURED(failed, check_commit(&c, &cfg));
	config_free(&cfg);

	assert_int_equal(failed, 0);
	assert_string_equal(out, "[OK] feat: add thing\n");
}

/* --- check_stream ----------------------------------------------------------*/

static int
run_stream(const char *input, const struct check_config *cfg)
{
	FILE *in = stream_of(input);
	assert_non_null(in);

	int failed;
	RUN_CAPTURED(failed, check_stream(in, cfg));
	fclose(in);
	return failed;
}

static void
test_stream_accepts_a_good_batch(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	int failed = run_stream("abc1234 feat: add thing\ndef5678 fix: correct thing\n", &cfg);
	config_free(&cfg);

	assert_int_equal(failed, 0);
	assert_int_equal(count_occurrences(out, "[OK]"), 2);
	assert_non_null(strstr(out, "[abc1234] feat: add thing"));
}

static void
test_stream_reports_the_bad_commit_in_a_mixed_batch(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	int failed = run_stream("abc1234 feat: add thing\ndef5678 bad commit message\n", &cfg);
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_int_equal(count_occurrences(out, "[OK]"), 1);
	assert_non_null(strstr(err, "[def5678] Non-conventional commit"));
}

/* An empty range is not a failure -- a pull request that changes nothing has
 * no bad commits -- but it is worth saying, since it usually means the range
 * was wrong. */
static void
test_stream_warns_on_empty_input(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	int failed = run_stream("", &cfg);
	config_free(&cfg);

	assert_int_equal(failed, 0);
	assert_non_null(strstr(err, "[WARN]"));
	assert_non_null(strstr(err, "No commits on stdin"));
}

static void
test_stream_rejects_a_malformed_line(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	int failed = run_stream("nospacehere\n", &cfg);
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_non_null(strstr(err, "Malformed input"));
	/* The expected layout is named, and the offending line quoted. */
	assert_non_null(strstr(err, "<hash> <subject>"));
	assert_non_null(strstr(err, "nospacehere"));
}

/* Which record layout is expected follows the flags rather than being sniffed,
 * so a pipeline that forgot to change --format fails loudly. */
static void
test_stream_rejects_a_plain_record_in_author_mode(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 1);
	int failed = run_stream("abc1234 feat: add thing\n", &cfg);
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_non_null(strstr(err, "Malformed input"));
}

static void
test_stream_reads_the_author_record(void **state)
{
	(void)state;
	struct check_config cfg = config_of("^Ada ", "@example\\.com$", 1);
	int failed = run_stream("abc1234\tAda Lovelace\tada@example.com\tG\tfeat: add thing\n", &cfg);
	config_free(&cfg);

	assert_int_equal(failed, 0);
	assert_non_null(strstr(out, "[abc1234] feat: add thing"));
}

/* An over-long line yields exactly one verdict: the tail must not come back
 * around as a second, bogus record. */
static void
test_stream_reports_an_over_long_line_once(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	char input[4096];

	memset(input, 'x', sizeof(input));
	memcpy(input, "abc1234 ", 8);
	input[sizeof(input) - 2] = '\n';
	input[sizeof(input) - 1] = '\0';

	int failed = run_stream(input, &cfg);
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_int_equal(count_occurrences(err, "[ERROR]"), 1);
}

/* --- check_file ------------------------------------------------------------*/

/* Writes `text` to a temp file and returns its path in `path`. mkstemp rather
 * than tmpfile: check_file takes a path, because opening it is one of the
 * paths under test. */
static void
write_message_file(char *path, size_t size, const char *text)
{
	snprintf(path, size, "/tmp/check_commits_test_XXXXXX");
	int fd = mkstemp(path);
	assert_true(fd >= 0);

	FILE *fp = fdopen(fd, "w");
	assert_non_null(fp);
	fputs(text, fp);
	fclose(fp);
}

static void
test_file_accepts_a_good_message(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	char path[64];
	int failed;

	write_message_file(path, sizeof(path), "feat: add thing\n\nA body paragraph.\n");
	RUN_CAPTURED(failed, check_file(path, &cfg));
	unlink(path);
	config_free(&cfg);

	assert_int_equal(failed, 0);
	/* Only the subject is judged; the body is not a second record. */
	assert_string_equal(out, "[OK] feat: add thing\n");
}

static void
test_file_rejects_a_bad_message(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	char path[64];
	int failed;

	write_message_file(path, sizeof(path), "bad commit message\n");
	RUN_CAPTURED(failed, check_file(path, &cfg));
	unlink(path);
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_non_null(strstr(err, "Non-conventional commit"));
}

static void
test_file_rejects_an_empty_message(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	char path[64];
	int failed;

	write_message_file(path, sizeof(path), "");
	RUN_CAPTURED(failed, check_file(path, &cfg));
	unlink(path);
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_non_null(strstr(err, "Empty commit message"));
}

/* An unreadable message file is a failure, not a pass: the hook must not let a
 * commit through because it could not find the message. */
static void
test_missing_file_is_a_failure(void **state)
{
	(void)state;
	struct check_config cfg = config_of(NULL, NULL, 0);
	int failed;

	RUN_CAPTURED(failed, check_file("/nonexistent/commit/message", &cfg));
	config_free(&cfg);

	assert_int_equal(failed, FAIL_SYNTAX);
	assert_non_null(strstr(err, "Cannot open commit message file"));
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test_setup(test_clean_commit_reports_ok, setup),
		cmocka_unit_test_setup(test_bad_subject_is_a_syntax_failure, setup),
		cmocka_unit_test_setup(test_name_mismatch_is_an_author_failure_only, setup),
		cmocka_unit_test_setup(test_email_mismatch_is_an_author_failure_only, setup),
		cmocka_unit_test_setup(test_matching_author_passes, setup),
		cmocka_unit_test_setup(test_unsigned_commit_rejected, setup),
		cmocka_unit_test_setup(test_untrusted_signature_rejected, setup),
		cmocka_unit_test_setup(test_every_failing_check_reports, setup),
		cmocka_unit_test_setup(test_missing_hash_is_omitted, setup),
		cmocka_unit_test_setup(test_stream_accepts_a_good_batch, setup),
		cmocka_unit_test_setup(test_stream_reports_the_bad_commit_in_a_mixed_batch, setup),
		cmocka_unit_test_setup(test_stream_warns_on_empty_input, setup),
		cmocka_unit_test_setup(test_stream_rejects_a_malformed_line, setup),
		cmocka_unit_test_setup(test_stream_rejects_a_plain_record_in_author_mode, setup),
		cmocka_unit_test_setup(test_stream_reads_the_author_record, setup),
		cmocka_unit_test_setup(test_stream_reports_an_over_long_line_once, setup),
		cmocka_unit_test_setup(test_file_accepts_a_good_message, setup),
		cmocka_unit_test_setup(test_file_rejects_a_bad_message, setup),
		cmocka_unit_test_setup(test_file_rejects_an_empty_message, setup),
		cmocka_unit_test_setup(test_missing_file_is_a_failure, setup),
	};

	return cmocka_run_group_tests_name("check", tests, NULL, NULL);
}
