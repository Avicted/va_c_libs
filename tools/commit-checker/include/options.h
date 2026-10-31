// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef OPTIONS_H
#define OPTIONS_H

#include <regex.h>
#include <stdio.h>

/* The optional author checks. All three are off unless a flag turns them on,
 * so the default behaviour is exactly the conventional-commit check. */
struct check_config
{
	int have_name;
	int have_email;
	int require_signed;
	regex_t name_re;
	regex_t email_re;
	const char *name_pattern;
	const char *email_pattern;
};

/* What the caller should do once the command line has been read. OPTS_DONE
 * covers --help and --version, which have already printed their output. */
enum parse_result
{
	OPTS_RUN,
	OPTS_DONE,
	OPTS_ERROR
};

/* Reads argv into `cfg` and `path` (`*path` stays NULL in batch mode). Any
 * diagnostic is printed here, so the caller only has to map the result onto an
 * exit status. `cfg` must be zeroed by the caller and passed to config_free
 * afterwards, whatever the result. */
enum parse_result
parse_args(int argc, const char *argv[], struct check_config *cfg, const char **path);

/* Releases the compiled patterns. Safe to call on a zeroed or partly filled
 * config, so every exit path can call it unconditionally: `make test-asan`
 * runs with detect_leaks=1 and would otherwise fail the build. */
void
config_free(struct check_config *cfg);

/* Returns 1 if any author check is turned on. This is also what selects the
 * stdin record layout. */
int
author_checks_enabled(const struct check_config *cfg);

/* Prints the syntax hint followed by the accepted types. Called again after a
 * failed run, so it is not confined to `usage`. */
void
print_syntax_hint(FILE *fp);

void
usage(FILE *fp, const char *prog);

/* Returns the value of `arg` if it is `--<flag>=<value>`, else NULL. Exposed
 * for the tests; parse_args is the only caller in the program. */
const char *
flag_value(const char *arg, const char *flag);

#endif /* OPTIONS_H */
