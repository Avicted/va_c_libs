// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef CHECK_H
#define CHECK_H

#include "options.h"
#include "record.h"

#include <stdio.h>

/* Failure kinds, so the trailing syntax hint is only printed when the syntax is
 * what actually failed. */
#define FAIL_SYNTAX 0x1
#define FAIL_AUTHOR 0x2

/* Reports the verdict for one commit, running every enabled check so a single
 * pass reports every problem rather than only the first. Returns a mask of the
 * FAIL_* kinds, i.e. 0 when the commit is clean. */
int
check_commit(const struct commit *c, const struct check_config *cfg);

/* commit-msg mode: the subject is the first line of the message file. */
int
check_file(const char *path, const struct check_config *cfg);

/* Batch mode: consumes one record per line of `in`, as produced by
 * `git log --format`. Returns a mask of the FAIL_* kinds. */
int
check_stream(FILE *in, const struct check_config *cfg);

#endif /* CHECK_H */
