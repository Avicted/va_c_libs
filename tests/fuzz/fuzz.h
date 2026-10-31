// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Shared by the libFuzzer harnesses: both libraries instantiated, and a CHECK that traps (so the
 * fuzzer reports a broken property exactly like a crash), even in a build without assertions. */
#ifndef VA_FUZZ_H
#define VA_FUZZ_H

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STRING_IMPLEMENTATION
#include "va_string.h"

#include <stdint.h>
#include <string.h>

#define CHECK(cond)                                                                                                    \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(cond))                                                                                                   \
		{                                                                                                              \
			__builtin_trap();                                                                                          \
		}                                                                                                              \
	} while (0)

/* part is empty or lies inside whole. */
static inline int
within(va_str_t part, va_str_t whole)
{
	return part.len == 0 ||
		   (part.data >= whole.data && part.len <= whole.len && part.data + part.len <= whole.data + whole.len);
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size);

#endif // VA_FUZZ_H
