// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <stdint.h>
#include <string.h>

#define VA_TEST_IMPLEMENTATION
#include "va_test.h"

static int
clamp(int v, int lo, int hi)
{
	return v < lo ? lo : v > hi ? hi : v;
}

static void
test_clamp_limits(va_test_t *t)
{
	VA_TEST_INT_EQ(t, clamp(-5, 0, 10), 0);
	VA_TEST_INT_EQ(t, clamp(50, 0, 10), 10);
	VA_TEST_INT_EQ(t, clamp(7, 0, 10), 7);
}

static void
test_strings_and_memory(va_test_t *t)
{
	const uint8_t a[] = {1, 2, 3};
	const uint8_t b[] = {1, 2, 3};

	VA_TEST_STR_EQ(t, "va_test", "va_test");
	VA_TEST_MEM_EQ(t, a, b, sizeof a);
	VA_TEST_NOT_NULL(t, strchr("abc", 'b'));
	VA_TEST_NULL(t, strchr("abc", 'z'));
}

int
main(void)
{
	// A test is a void function taking the context; list them and run them. The return value is 0
	// when every test passed, so it can be returned from main as is.
	const va_test_case_t cases[] = {
		VA_TEST_CASE(test_clamp_limits),
		VA_TEST_CASE(test_strings_and_memory),
	};
	return VA_TEST_RUN(cases);
}
