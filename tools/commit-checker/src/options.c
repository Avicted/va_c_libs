// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "options.h"

#include "conventional.h"
#include "record.h"
#include "report.h"
#include "va_string.h"

#define SYNTAX                                                                                                         \
	"Commit syntax must be: <type>(<scope>)!: <description>\n"                                                         \
	"Both (<scope>) and ! are optional, so <type>: <description> is enough."

/* Defined by the build from the root VERSION file; the fallback keeps a plain
 * hand-rolled compile of the sources working. */
#ifndef CHECK_COMMITS_VERSION
#define CHECK_COMMITS_VERSION "unknown"
#endif

int
author_checks_enabled(const struct check_config *cfg)
{
	return cfg->have_name || cfg->have_email || cfg->require_signed;
}

void
config_free(struct check_config *cfg)
{
	if (cfg->have_name)
	{
		regfree(&cfg->name_re);
		cfg->have_name = 0;
	}
	if (cfg->have_email)
	{
		regfree(&cfg->email_re);
		cfg->have_email = 0;
	}
}

void
print_syntax_hint(FILE *fp)
{
	/* The types are named explicitly because the common failure is a near-miss
	 * on the type word, which the <type> placeholder alone gives no way to
	 * spot. */
	fprintf(fp, "%s\nValid types are:", SYNTAX);

	const char **types = conventional_types();
	for (int i = 0; types[i] != NULL; i++)
	{
		fprintf(fp, "%s %s", i == 0 ? "" : ",", types[i]);
	}
	fprintf(fp, "\n");
}

void
usage(FILE *fp, const char *prog)
{
	fprintf(fp,
			"usage: %s [options] [commit-msg-file]\n"
			"       git log --format='%%h %%s' <range> | %s\n"
			"\n"
			"  -h, --help             show this message\n"
			"  -V, --version          print the version\n"
			"\n"
			"Author checks, all off by default and batch mode only:\n"
			"\n"
			"  --author-name=REGEX    author name must match REGEX\n"
			"  --author-email=REGEX   author email must match REGEX\n"
			"  --require-signed       commit must carry a good, trusted signature\n"
			"\n"
			"Patterns are POSIX extended regexes matched anywhere in the value;\n"
			"anchor them with ^ and $ to match the whole of it. Any author check\n"
			"switches stdin to the five-field record \"%s\":\n"
			"\n"
			"       git log --format='%s' <range> | %s\n"
			"\n",
			prog, prog, AUTHOR_RECORD, AUTHOR_FORMAT, prog);

	print_syntax_hint(fp);
}

const char *
flag_value(const char *arg, const char *flag)
{
	va_str_t f = va_str_from(flag);
	if (!va_str_starts_with(va_str_from(arg), f) || arg[f.len] != '=')
	{
		return NULL;
	}
	return arg + f.len + 1;
}

/* Compiles `pattern` into `re`. Returns 1 on success; on failure it reports the
 * reason, since a rejected pattern is a configuration mistake worth naming. */
static int
compile_pattern(regex_t *re, const char *pattern, const char *flag)
{
	int rc = regcomp(re, pattern, REG_EXTENDED | REG_NOSUB);
	if (rc != 0)
	{
		char err[256];
		regerror(rc, re, err, sizeof(err));
		report_error("Invalid regex for %s: %s\n", flag, err);
		return 0;
	}
	return 1;
}

enum parse_result
parse_args(int argc, const char *argv[], struct check_config *cfg, const char **path)
{
	*path = NULL;

	/* Flags are matched before anything is taken for a path: otherwise `--help`
	 * is reported as an unopenable commit-message file. */
	for (int i = 1; i < argc; i++)
	{
		const char *arg = argv[i];
		va_str_t a = va_str_from(arg);
		const char *val;

		if (va_str_eq(a, VA_STR_LIT("-h")) || va_str_eq(a, VA_STR_LIT("--help")))
		{
			usage(stdout, argv[0]);
			return OPTS_DONE;
		}
		if (va_str_eq(a, VA_STR_LIT("-V")) || va_str_eq(a, VA_STR_LIT("--version")))
		{
			printf("check_commits %s\n", CHECK_COMMITS_VERSION);
			return OPTS_DONE;
		}
		if (va_str_eq(a, VA_STR_LIT("--require-signed")))
		{
			cfg->require_signed = 1;
			continue;
		}
		if ((val = flag_value(arg, "--author-name")) != NULL)
		{
			if (!compile_pattern(&cfg->name_re, val, "--author-name"))
			{
				return OPTS_ERROR;
			}
			cfg->have_name = 1;
			cfg->name_pattern = val;
			continue;
		}
		if ((val = flag_value(arg, "--author-email")) != NULL)
		{
			if (!compile_pattern(&cfg->email_re, val, "--author-email"))
			{
				return OPTS_ERROR;
			}
			cfg->have_email = 1;
			cfg->email_pattern = val;
			continue;
		}
		if (arg[0] == '-' || *path != NULL)
		{
			usage(stderr, argv[0]);
			return OPTS_ERROR;
		}
		*path = arg;
	}

	/* A commit-message file carries no author identity, so the author flags
	 * have nothing to read. Failing here beats passing silently, which would
	 * look like the checks ran. */
	if (*path != NULL && author_checks_enabled(cfg))
	{
		report_error("Author checks need the batch stdin record; a commit message file has no author.\n");
		return OPTS_ERROR;
	}

	return OPTS_RUN;
}
