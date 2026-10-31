// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef CONVENTIONAL_H
#define CONVENTIONAL_H

/* Returns 1 if `msg` is a valid conventional-commit subject line:
 * <type>(<scope>)!: <description>, where scope and ! are optional.
 * Merge commits are accepted verbatim. */
int
is_conventional(const char *msg);

/* Returns the NULL-terminated list of accepted types, so diagnostics can name
 * them without keeping a second copy that could drift out of sync. */
const char **
conventional_types(void);

#endif /* CONVENTIONAL_H */
