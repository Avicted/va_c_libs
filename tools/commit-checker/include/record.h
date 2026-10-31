// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef RECORD_H
#define RECORD_H

#include <stdio.h>

/* The two stdin record layouts. Which one is expected is decided by the flags
 * rather than sniffed, so enabling an author check can never silently change
 * how an existing pipeline's input is read. */
#define PLAIN_RECORD  "<hash> <subject>"
#define AUTHOR_RECORD "<hash>\\t<name>\\t<email>\\t<G?>\\t<subject>"
#define AUTHOR_FORMAT "%h%x09%an%x09%ae%x09%G?%x09%s"

#define AUTHOR_FIELDS 5

/* One commit's fields. `hash` is NULL when validating a lone message file, and
 * the author fields are NULL unless the extended record was parsed. */
struct commit
{
	const char *hash;
	const char *name;
	const char *email;
	const char *sig;
	const char *subject;
};

/* Reads one line into `buf`, strips the trailing CR/LF, and drains the
 * remainder of an over-long line so it is never re-parsed as a new record.
 * Returns 0 at end of input. */
int
read_line(FILE *fp, char *buf, size_t size);

/* Splits `line` in place into the plain record's two fields. Returns 0 if the
 * line carries no separator, leaving `line` untouched so the caller can still
 * report the record verbatim. */
int
parse_plain_record(char *line, struct commit *c);

/* Splits `line` in place into the five tab-separated author-mode fields; the
 * last one absorbs any further tabs, since only the subject can contain them.
 * Returns 0 when a field is missing, leaving `line` untouched. */
int
parse_author_record(char *line, struct commit *c);

#endif /* RECORD_H */
