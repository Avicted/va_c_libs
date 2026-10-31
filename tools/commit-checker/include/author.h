// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#ifndef AUTHOR_H
#define AUTHOR_H

#include <regex.h>

/* Returns 1 if `value` matches the compiled pattern. The match is a substring
 * match, as POSIX regexec defines it: anchor with ^ and $ to require the whole
 * value to match. */
int
author_matches(const regex_t *re, const char *value);

/* Returns 1 if `status` (a git `%G?` field) denotes a good, trusted signature.
 * Only "G" qualifies: U, X, Y and R are signed but not trusted, B is a bad
 * signature, E cannot be checked and N is unsigned. */
int
signature_is_good(const char *status);

#endif /* AUTHOR_H */
