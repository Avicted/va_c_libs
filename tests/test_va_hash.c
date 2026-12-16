// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#define VA_HASH_IMPLEMENTATION
#include "va_hash.h"

#include <stdio.h>
#include <string.h>

#define CHECK(name, cond)                                                                                              \
	do                                                                                                                 \
	{                                                                                                                  \
		if (!(cond))                                                                                                   \
		{                                                                                                              \
			printf("%-32s failed (line %d)\n", name, __LINE__);                                                        \
			return -1;                                                                                                 \
		}                                                                                                              \
	} while (0)

static int
test_fnv1a_vectors(void)
{
	// Published FNV-1a test vectors.
	CHECK("fnv1a32 empty", va_hash_fnv1a32("", 0) == 0x811C9DC5u);
	CHECK("fnv1a32 a", va_hash_fnv1a32("a", 1) == 0xE40C292Cu);
	CHECK("fnv1a32 foobar", va_hash_fnv1a32("foobar", 6) == 0xBF9CF968u);
	CHECK("fnv1a64 empty", va_hash_fnv1a64("", 0) == 0xCBF29CE484222325ULL);
	CHECK("fnv1a64 a", va_hash_fnv1a64("a", 1) == 0xAF63DC4C8601EC8CULL);
	CHECK("fnv1a64 foobar", va_hash_fnv1a64("foobar", 6) == 0x85944171F73967E8ULL);
	CHECK("fnv null empty",
		  va_hash_fnv1a32(NULL, 0) == 0x811C9DC5u && va_hash_fnv1a64(NULL, 0) == 0xCBF29CE484222325ULL);
	printf("%-32s passed\n", "test_fnv1a_vectors");
	return 0;
}

static int
test_u64(void)
{
	// First output of splitmix64 seeded with 0.
	CHECK("u64 splitmix vector", va_hash_u64(0) == 0xE220A8397B1DCDAFULL);
	CHECK("u64 differs", va_hash_u64(1) != va_hash_u64(2));
	// Single-bit flips change about half the output bits.
	for (unsigned b = 0; b < 64; b++)
	{
		uint64_t d = va_hash_u64(0x123456789ABCDEFULL) ^ va_hash_u64(0x123456789ABCDEFULL ^ (1ULL << b));
		unsigned bits = 0;
		for (; d; d &= d - 1)
		{
			bits++;
		}
		CHECK("u64 avalanche", bits >= 16 && bits <= 48);
	}
	printf("%-32s passed\n", "test_u64");
	return 0;
}

static int
test_bytes_properties(void)
{
	unsigned char buf[64];
	for (unsigned i = 0; i < sizeof buf; i++)
	{
		buf[i] = (unsigned char)(i * 7 + 1);
	}

	// Deterministic, and sensitive to the seed, to every length and to every byte.
	CHECK("bytes deterministic", va_hash_bytes(buf, 40, 5) == va_hash_bytes(buf, 40, 5));
	CHECK("bytes seed", va_hash_bytes(buf, 40, 5) != va_hash_bytes(buf, 40, 6));
	CHECK("bytes empty", va_hash_bytes(NULL, 0, 1) == va_hash_bytes(buf, 0, 1));
	CHECK("bytes empty seed", va_hash_bytes(NULL, 0, 1) != va_hash_bytes(NULL, 0, 2));

	uint64_t seen[sizeof buf + 1];
	for (size_t n = 0; n <= sizeof buf; n++)
	{
		seen[n] = va_hash_bytes(buf, n, 0);
		for (size_t m = 0; m < n; m++)
		{
			CHECK("bytes length collision", seen[m] != seen[n]);
		}
	}

	for (size_t n = 1; n <= sizeof buf; n++)
	{
		uint64_t base = va_hash_bytes(buf, n, 9);
		for (size_t i = 0; i < n; i++)
		{
			buf[i] ^= 0x01;
			CHECK("bytes byte sensitivity", va_hash_bytes(buf, n, 9) != base);
			buf[i] ^= 0x01;
		}
	}

	// Alignment of the input does not matter.
	unsigned char shifted[sizeof buf + 8];
	for (size_t off = 0; off < 8; off++)
	{
		memcpy(shifted + off, buf, sizeof buf);
		CHECK("bytes unaligned", va_hash_bytes(shifted + off, sizeof buf, 3) == va_hash_bytes(buf, sizeof buf, 3));
	}
	printf("%-32s passed\n", "test_bytes_properties");
	return 0;
}

static int
test_bytes_golden(void)
{
	// Pinned results: the hash is part of the contract (stored hashes stay valid), so a change
	// here is a breaking change of the library, whatever the platform.
	CHECK("golden empty", va_hash_bytes("", 0, 0) == 0xD8A310150DF90781ULL);
	CHECK("golden a", va_hash_bytes("a", 1, 0) == 0x4A3A2ED4EBFF0A10ULL);
	CHECK("golden 8 bytes", va_hash_bytes("12345678", 8, 0) == 0x41BFDD3405C2D2ACULL);
	CHECK("golden 13 bytes", va_hash_bytes("hello, world!", 13, 42) == 0x981D6C236A76CFF3ULL);
	printf("%-32s passed\n", "test_bytes_golden");
	return 0;
}

static int
test_combine(void)
{
	uint64_t ab = va_hash_combine(va_hash_combine(7, 1), 2);
	uint64_t ba = va_hash_combine(va_hash_combine(7, 2), 1);
	CHECK("combine order", ab != ba);
	CHECK("combine deterministic", ab == va_hash_combine(va_hash_combine(7, 1), 2));
	CHECK("combine value", va_hash_combine(7, 1) != va_hash_combine(7, 2));
	CHECK("combine seed", va_hash_combine(7, 1) != va_hash_combine(8, 1));
	printf("%-32s passed\n", "test_combine");
	return 0;
}

static int
test_version(void)
{
	CHECK("version", strcmp(VA_HASH_VERSION, "0.1.0") == 0 && VA_HASH_VERSION_MAJOR == 0 &&
						 VA_HASH_VERSION_MINOR == 1 && VA_HASH_VERSION_PATCH == 0);
	printf("%-32s passed\n", "test_version");
	return 0;
}

int
main(void)
{
	int (*tests[])(void) = {test_fnv1a_vectors, test_u64,	  test_bytes_properties,
							test_bytes_golden,	test_combine, test_version};
	size_t failed = 0;
	for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
	{
		failed += tests[i]() != 0;
	}
	printf("\nTests completed: %zu passed, %zu failed.\n", sizeof tests / sizeof tests[0] - failed, failed);
	return failed ? 1 : 0;
}
