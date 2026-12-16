// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The same suite with the compiler builtins switched off: the portable C fallbacks run against the
 * same references. */
#define VA_BITS_NO_BUILTINS
#include "test_va_bits.h"
