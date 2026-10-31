// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "check.h"

#include "author.h"
#include "conventional.h"
#include "report.h"

#include <stdio.h>

int
check_commit(const struct commit *c, const struct check_config *cfg)
{
	int failed = 0;
	const char *hash = c->hash ? c->hash : "";

	if (!is_conventional(c->subject))
	{
		report_error("%sNon-conventional commit: \"%s\"\n", hash, c->subject);
		failed |= FAIL_SYNTAX;
	}

	if (cfg->have_name && !author_matches(&cfg->name_re, c->name))
	{
		report_error("%sAuthor name does not match /%s/: \"%s\"\n", hash, cfg->name_pattern, c->name);
		failed |= FAIL_AUTHOR;
	}

	if (cfg->have_email && !author_matches(&cfg->email_re, c->email))
	{
		report_error("%sAuthor email does not match /%s/: \"%s\"\n", hash, cfg->email_pattern, c->email);
		failed |= FAIL_AUTHOR;
	}

	if (cfg->require_signed && !signature_is_good(c->sig))
	{
		report_error("%sCommit has no good, trusted signature (%%G? = %s)\n", hash, c->sig);
		failed |= FAIL_AUTHOR;
	}

	if (!failed)
	{
		report_ok("%s%s\n", hash, c->subject);
	}
	return failed;
}

int
check_file(const char *path, const struct check_config *cfg)
{
	FILE *fp = fopen(path, "r");
	if (!fp)
	{
		report_error("Cannot open commit message file: %s\n", path);
		return FAIL_SYNTAX;
	}

	char line[1024];
	int failed = 0;
	if (read_line(fp, line, sizeof(line)))
	{
		struct commit c = {.subject = line};
		failed = check_commit(&c, cfg);
	}
	else
	{
		report_error("Empty commit message.\n");
		failed = FAIL_SYNTAX;
	}
	fclose(fp);
	return failed;
}

int
check_stream(FILE *in, const struct check_config *cfg)
{
	char line[1024];
	int failed = 0;
	int count = 0;
	int author_mode = author_checks_enabled(cfg);
	const char *record = author_mode ? AUTHOR_RECORD : PLAIN_RECORD;

	while (read_line(in, line, sizeof(line)))
	{
		count++;

		struct commit c = {0};
		char hash[64];

		if (!(author_mode ? parse_author_record(line, &c) : parse_plain_record(line, &c)))
		{
			report_error("Malformed input, expected \"%s\": \"%s\"\n", record, line);
			failed |= FAIL_SYNTAX;
			continue;
		}

		/* Precision bounds the field: git object names are at most 40 chars. */
		snprintf(hash, sizeof(hash), "[%.40s] ", c.hash);
		c.hash = hash;

		failed |= check_commit(&c, cfg);
	}

	if (count == 0)
	{
		report_warn("No commits on stdin to inspect.\n");
	}
	return failed;
}
