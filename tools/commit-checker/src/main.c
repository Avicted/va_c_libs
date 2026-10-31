// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "check.h"
#include "options.h"
#include "report.h"

#include <stdio.h>

int
main(int argc, const char *argv[])
{
	struct check_config cfg = {0};
	const char *path = NULL;

	report_init();

	enum parse_result parsed = parse_args(argc, argv, &cfg, &path);
	if (parsed != OPTS_RUN)
	{
		config_free(&cfg);
		return parsed == OPTS_DONE ? 0 : 2;
	}

	int failed = path ? check_file(path, &cfg) : check_stream(stdin, &cfg);
	config_free(&cfg);

	if (failed & FAIL_SYNTAX)
	{
		fprintf(stderr, "\n");
		print_syntax_hint(stderr);
	}
	return failed ? 1 : 0;
}
