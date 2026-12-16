// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include "author.h"

#include "va_string.h"

int
author_matches(const regex_t *re, const char *value)
{
	return regexec(re, value, 0, NULL, 0) == 0;
}

int
signature_is_good(const char *status)
{
	return va_str_eq(va_str_from(status), VA_STR_LIT("G"));
}
