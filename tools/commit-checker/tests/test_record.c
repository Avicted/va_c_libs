// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "record.h"

/* cmocka requires these, in this order, before its own header. */
#include <stdarg.h>
#include <stddef.h>
#include <setjmp.h>
#include <stdint.h>

#include <cmocka.h>

#include "capture.h"

#include <string.h>

/* --- read_line -------------------------------------------------------------*/

static void
test_reads_one_line_at_a_time(void **state)
{
	(void)state;
	FILE *in = stream_of("first\nsecond\n");
	char buf[64];

	assert_non_null(in);
	assert_int_equal(read_line(in, buf, sizeof(buf)), 1);
	assert_string_equal(buf, "first");
	assert_int_equal(read_line(in, buf, sizeof(buf)), 1);
	assert_string_equal(buf, "second");
	assert_int_equal(read_line(in, buf, sizeof(buf)), 0);
	fclose(in);
}

/* Records produced on Windows, or piped through a tool that rewrites line
 * endings, must not carry a stray CR into the subject. */
static void
test_strips_carriage_return(void **state)
{
	(void)state;
	FILE *in = stream_of("feat: add thing\r\n");
	char buf[64];

	assert_non_null(in);
	assert_int_equal(read_line(in, buf, sizeof(buf)), 1);
	assert_string_equal(buf, "feat: add thing");
	fclose(in);
}

static void
test_reads_final_line_without_newline(void **state)
{
	(void)state;
	FILE *in = stream_of("no trailing newline");
	char buf[64];

	assert_non_null(in);
	assert_int_equal(read_line(in, buf, sizeof(buf)), 1);
	assert_string_equal(buf, "no trailing newline");
	assert_int_equal(read_line(in, buf, sizeof(buf)), 0);
	fclose(in);
}

static void
test_empty_stream_reads_nothing(void **state)
{
	(void)state;
	FILE *in = stream_of("");
	char buf[64];

	assert_non_null(in);
	assert_int_equal(read_line(in, buf, sizeof(buf)), 0);
	fclose(in);
}

/* A zero-sized buffer has nowhere to write, so it must be rejected before
 * fgets ever sees it rather than passed through with a narrowed 0. */
static void
test_zero_size_buffer_rejected(void **state)
{
	(void)state;
	FILE *in = stream_of("feat: add thing\n");
	char buf[1];

	assert_non_null(in);
	assert_int_equal(read_line(in, buf, 0), 0);
	fclose(in);
}

/* The tail of an over-long line is dropped rather than returned as a further
 * line: otherwise one long subject would be re-parsed as several bogus records
 * and reported several times. */
static void
test_over_long_line_is_truncated_not_split(void **state)
{
	(void)state;
	FILE *in = stream_of("0123456789abcdef\nnext\n");
	char buf[8];

	assert_non_null(in);
	assert_int_equal(read_line(in, buf, sizeof(buf)), 1);
	assert_string_equal(buf, "0123456");
	assert_int_equal(read_line(in, buf, sizeof(buf)), 1);
	assert_string_equal(buf, "next");
	assert_int_equal(read_line(in, buf, sizeof(buf)), 0);
	fclose(in);
}

/* --- parse_plain_record ----------------------------------------------------*/

static void
test_plain_record_splits_hash_and_subject(void **state)
{
	(void)state;
	char line[] = "abc1234 feat: add thing";
	struct commit c = {0};

	assert_int_equal(parse_plain_record(line, &c), 1);
	assert_string_equal(c.hash, "abc1234");
	assert_string_equal(c.subject, "feat: add thing");
}

/* Only the first space separates: the rest belong to the subject. */
static void
test_plain_record_keeps_spaces_in_subject(void **state)
{
	(void)state;
	char line[] = "abc1234 feat(x): a b c";
	struct commit c = {0};

	assert_int_equal(parse_plain_record(line, &c), 1);
	assert_string_equal(c.hash, "abc1234");
	assert_string_equal(c.subject, "feat(x): a b c");
}

/* git emits the separator even for an empty subject, so this is a parseable
 * record with an empty subject rather than a malformed one. */
static void
test_plain_record_accepts_empty_subject(void **state)
{
	(void)state;
	char line[] = "abc1234 ";
	struct commit c = {0};

	assert_int_equal(parse_plain_record(line, &c), 1);
	assert_string_equal(c.hash, "abc1234");
	assert_string_equal(c.subject, "");
}

static void
test_plain_record_without_separator_rejected(void **state)
{
	(void)state;
	char line[] = "nospacehere";
	struct commit c = {0};

	assert_int_equal(parse_plain_record(line, &c), 0);
	/* Left intact, so the diagnostic can quote the record verbatim. */
	assert_string_equal(line, "nospacehere");
}

/* --- parse_author_record ---------------------------------------------------*/

static void
test_author_record_splits_five_fields(void **state)
{
	(void)state;
	char line[] = "abc1234\tAda Lovelace\tada@example.com\tG\tfeat: add thing";
	struct commit c = {0};

	assert_int_equal(parse_author_record(line, &c), 1);
	assert_string_equal(c.hash, "abc1234");
	assert_string_equal(c.name, "Ada Lovelace");
	assert_string_equal(c.email, "ada@example.com");
	assert_string_equal(c.sig, "G");
	assert_string_equal(c.subject, "feat: add thing");
}

/* Only the subject can contain tabs, so the last field absorbs the rest of the
 * line rather than starting a sixth field. */
static void
test_author_record_keeps_tabs_in_subject(void **state)
{
	(void)state;
	char line[] = "abc1234\tAda\tada@example.com\tG\tfeat: a\ttabbed\tsubject";
	struct commit c = {0};

	assert_int_equal(parse_author_record(line, &c), 1);
	assert_string_equal(c.sig, "G");
	assert_string_equal(c.subject, "feat: a\ttabbed\tsubject");
}

/* An unsigned commit by an author with no configured name still produces five
 * fields, some of them empty; that is data, not a malformed record. */
static void
test_author_record_accepts_empty_fields(void **state)
{
	(void)state;
	char line[] = "abc1234\t\t\tN\t";
	struct commit c = {0};

	assert_int_equal(parse_author_record(line, &c), 1);
	assert_string_equal(c.hash, "abc1234");
	assert_string_equal(c.name, "");
	assert_string_equal(c.email, "");
	assert_string_equal(c.sig, "N");
	assert_string_equal(c.subject, "");
}

static void
test_author_record_with_too_few_fields_rejected(void **state)
{
	(void)state;
	char line[] = "abc1234\tAda\tada@example.com\tG";
	struct commit c = {0};

	assert_int_equal(parse_author_record(line, &c), 0);
	/* Untouched: nothing may be split until every separator is known to exist. */
	assert_string_equal(line, "abc1234\tAda\tada@example.com\tG");
}

/* The plain layout is not accidentally readable as an author record; this is
 * what turns a pipeline that forgot to change --format into a clear error. */
static void
test_plain_line_rejected_as_author_record(void **state)
{
	(void)state;
	char line[] = "abc1234 feat: add thing";
	struct commit c = {0};

	assert_int_equal(parse_author_record(line, &c), 0);
	assert_string_equal(line, "abc1234 feat: add thing");
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_reads_one_line_at_a_time),
		cmocka_unit_test(test_strips_carriage_return),
		cmocka_unit_test(test_reads_final_line_without_newline),
		cmocka_unit_test(test_empty_stream_reads_nothing),
		cmocka_unit_test(test_zero_size_buffer_rejected),
		cmocka_unit_test(test_over_long_line_is_truncated_not_split),
		cmocka_unit_test(test_plain_record_splits_hash_and_subject),
		cmocka_unit_test(test_plain_record_keeps_spaces_in_subject),
		cmocka_unit_test(test_plain_record_accepts_empty_subject),
		cmocka_unit_test(test_plain_record_without_separator_rejected),
		cmocka_unit_test(test_author_record_splits_five_fields),
		cmocka_unit_test(test_author_record_keeps_tabs_in_subject),
		cmocka_unit_test(test_author_record_accepts_empty_fields),
		cmocka_unit_test(test_author_record_with_too_few_fields_rejected),
		cmocka_unit_test(test_plain_line_rejected_as_author_record),
	};

	return cmocka_run_group_tests_name("record", tests, NULL, NULL);
}
