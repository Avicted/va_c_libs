// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The one translation unit that instantiates both libraries for the va_test suites.
 * VA_STR_ARENA comes from the Makefile, so va_string.h's arena-backed builder is built. */
#define VA_TEST_IMPLEMENTATION
#include "va_test.h"

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STR_IMPLEMENTATION
#include "va_string.h"
