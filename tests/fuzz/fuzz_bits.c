// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The input is a program for the bitset: resizes, puts, unsets, flips, fills, clears and queries,
 * run against a plain bool array. After every step the set and the model must agree, including the
 * zero-tail invariant that growing relies on. */
#include "fuzz.h"

#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"

enum
{
	MAX_BITS = 1024
};

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	bool model[MAX_BITS] = {false};
	size_t nbits = 0;
	va_bits_set_t s;
	va_bits_set_init(&s);

	for (size_t i = 0; i + 2 < size; i += 3)
	{
		const unsigned op = data[i] % 8;
		const size_t arg = (size_t)(data[i + 1] | (data[i + 2] << 8)) % MAX_BITS;
		switch (op)
		{
		case 0:
			CHECK(va_bits_set_resize(&s, arg));
			for (size_t b = arg; b < nbits; b++)
			{
				model[b] = false;
			}
			nbits = arg;
			break;
		case 1:
		case 2:
			if (nbits > 0)
			{
				va_bits_set_put(&s, arg % nbits);
				model[arg % nbits] = true;
			}
			break;
		case 3:
			if (nbits > 0)
			{
				va_bits_set_unset(&s, arg % nbits);
				model[arg % nbits] = false;
			}
			break;
		case 4:
			if (nbits > 0)
			{
				va_bits_set_flip(&s, arg % nbits);
				model[arg % nbits] = !model[arg % nbits];
			}
			break;
		case 5:
			va_bits_set_fill(&s);
			for (size_t b = 0; b < nbits; b++)
			{
				model[b] = true;
			}
			break;
		case 6:
			va_bits_set_clear(&s);
			for (size_t b = 0; b < nbits; b++)
			{
				model[b] = false;
			}
			break;
		default:
		{
			size_t want = nbits;
			for (size_t b = arg; b < nbits; b++)
			{
				if (model[b])
				{
					want = b;
					break;
				}
			}
			size_t got = nbits;
			CHECK(va_bits_set_next(&s, arg, &got) == (want < nbits));
			CHECK(want >= nbits || got == want);
			break;
		}
		}

		CHECK(s.nbits == nbits);
		size_t count = 0;
		for (size_t b = 0; b < nbits; b++)
		{
			CHECK(va_bits_set_get(&s, b) == model[b]);
			count += model[b];
		}
		CHECK(va_bits_set_count(&s) == count);
		for (size_t b = nbits; b < s.cap * 64; b++)
		{
			CHECK(((s.words[b / 64] >> (b % 64)) & 1) == 0);
		}
	}
	va_bits_set_free(&s);
	return 0;
}
