// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The va_bits suite, shared by test_va_bits.c (compiler builtins) and test_va_bits_portable.c
 * (VA_BITS_NO_BUILTINS), so both code paths are checked against the same naive references. */
#ifndef VA_TEST_BITS_H
#define VA_TEST_BITS_H
#define VA_BITS_ARENA
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"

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

static uint64_t rng_state = 0x9E3779B97F4A7C15ULL;

static uint64_t
rng(void)
{
	rng_state ^= rng_state << 13;
	rng_state ^= rng_state >> 7;
	rng_state ^= rng_state << 17;
	return rng_state;
}

/* Edge values first, then random ones; every shape of value gets used. */
static uint64_t
sample(unsigned i)
{
	static const uint64_t edge[] = {0,
									1,
									2,
									3,
									0x7FFFFFFFULL,
									0x80000000ULL,
									0xFFFFFFFFULL,
									0x100000000ULL,
									0x7FFFFFFFFFFFFFFFULL,
									0x8000000000000000ULL,
									0xFFFFFFFFFFFFFFFFULL,
									0x0123456789ABCDEFULL};
	if (i < sizeof edge / sizeof edge[0])
	{
		return edge[i];
	}
	const uint64_t v = rng();
	return v >> (rng() % 64); /* random magnitude, so the leading zeros vary */
}

#define SAMPLES 4000

/* ---- naive references ---- */

static unsigned
ref_popcount(uint64_t x)
{
	unsigned n = 0;
	for (unsigned i = 0; i < 64; i++)
	{
		n += (unsigned)((x >> i) & 1);
	}
	return n;
}

static unsigned
ref_clz(uint64_t x, unsigned width)
{
	unsigned n = 0;
	for (unsigned i = width; i > 0 && !((x >> (i - 1)) & 1); i--)
	{
		n++;
	}
	return n;
}

static unsigned
ref_ctz(uint64_t x, unsigned width)
{
	unsigned n = 0;
	while (n < width && !((x >> n) & 1))
	{
		n++;
	}
	return n;
}

static int
test_count_bits(void)
{
	for (unsigned i = 0; i < SAMPLES; i++)
	{
		const uint64_t x = sample(i);
		const uint32_t y = (uint32_t)x;
		CHECK("popcount64", va_bits_popcount64(x) == ref_popcount(x));
		CHECK("popcount32", va_bits_popcount32(y) == ref_popcount(y));
		CHECK("clz64", va_bits_clz64(x) == ref_clz(x, 64));
		CHECK("clz32", va_bits_clz32(y) == ref_clz(y, 32));
		CHECK("ctz64", va_bits_ctz64(x) == ref_ctz(x, 64));
		CHECK("ctz32", va_bits_ctz32(y) == ref_ctz(y, 32));
	}
	CHECK("zero", va_bits_clz32(0) == 32 && va_bits_ctz32(0) == 32 && va_bits_clz64(0) == 64 &&
					  va_bits_ctz64(0) == 64 && va_bits_popcount64(0) == 0);
	CHECK("all ones", va_bits_popcount32(0xFFFFFFFFu) == 32 && va_bits_popcount64(~(uint64_t)0) == 64);
	printf("%-32s passed\n", "test_count_bits");
	return 0;
}

static int
test_rotate(void)
{
	for (unsigned i = 0; i < 200; i++)
	{
		const uint64_t x = sample(i);
		const uint32_t y = (uint32_t)x;
		for (unsigned r = 0; r < 200; r++)
		{
			const unsigned r64 = r % 64;
			const unsigned r32 = r % 32;
			const uint64_t l64 = r64 == 0 ? x : (x << r64) | (x >> (64 - r64));
			const uint32_t l32 = r32 == 0 ? y : (y << r32) | (y >> (32 - r32));
			CHECK("rotl64", va_bits_rotl64(x, r) == l64);
			CHECK("rotl32", va_bits_rotl32(y, r) == l32);
			CHECK("rotr64", va_bits_rotr64(x, r) == va_bits_rotl64(x, 64 - r64));
			CHECK("rotr32", va_bits_rotr32(y, r) == va_bits_rotl32(y, 32 - r32));
			CHECK("rot round trip", va_bits_rotr64(va_bits_rotl64(x, r), r) == x);
		}
	}
	CHECK("rot known", va_bits_rotl32(0x80000001u, 1) == 3 && va_bits_rotr32(3, 1) == 0x80000001u &&
						   va_bits_rotl64(0x8000000000000000ULL, 1) == 1);
	printf("%-32s passed\n", "test_rotate");
	return 0;
}

static int
test_pow2_log2(void)
{
	for (unsigned i = 0; i < 64; i++)
	{
		const uint64_t p = (uint64_t)1 << i;
		CHECK("is_pow2 64", va_bits_is_pow2_64(p) && va_bits_log2_64(p) == i);
		CHECK("not pow2 neighbours", i == 0 || (!va_bits_is_pow2_64(p + 1) && !va_bits_is_pow2_64(p | (p >> 1))));
		CHECK("log2 64 top", va_bits_log2_64(p | (p - 1)) == i);
		CHECK("next 64", va_bits_next_pow2_64(p) == p);
		if (i < 32)
		{
			const uint32_t q = (uint32_t)p;
			CHECK("is_pow2 32", va_bits_is_pow2_32(q) && va_bits_log2_32(q) == i);
			CHECK("next 32", va_bits_next_pow2_32(q) == q);
			CHECK("log2 32 top", va_bits_log2_32(q | (q - 1)) == i);
		}
	}
	CHECK("zero not pow2", !va_bits_is_pow2_32(0) && !va_bits_is_pow2_64(0));
	CHECK("three not pow2", !va_bits_is_pow2_32(3) && !va_bits_is_pow2_64(6));
	for (uint32_t x = 0; x < 3000; x++)
	{
		uint32_t want = 1;
		while (want < x)
		{
			want <<= 1;
		}
		CHECK("next_pow2 32", va_bits_next_pow2_32(x) == want);
		CHECK("next_pow2 64", va_bits_next_pow2_64(x) == want);
	}
	CHECK("next 32 edge", va_bits_next_pow2_32(0x80000000u) == 0x80000000u && va_bits_next_pow2_32(0x80000001u) == 0 &&
							  va_bits_next_pow2_32(0xFFFFFFFFu) == 0);
	CHECK("next 64 edge", va_bits_next_pow2_64(0x8000000000000000ULL) == 0x8000000000000000ULL &&
							  va_bits_next_pow2_64(0x8000000000000001ULL) == 0 &&
							  va_bits_next_pow2_64(~(uint64_t)0) == 0);
	CHECK("next 64 over 32", va_bits_next_pow2_64(0x100000001ULL) == 0x200000000ULL);
	printf("%-32s passed\n", "test_pow2_log2");
	return 0;
}

static int
test_bswap(void)
{
	CHECK("bswap16", va_bits_bswap16(0x1234) == 0x3412);
	CHECK("bswap32", va_bits_bswap32(0x12345678u) == 0x78563412u);
	CHECK("bswap64", va_bits_bswap64(0x0123456789ABCDEFULL) == 0xEFCDAB8967452301ULL);
	for (unsigned i = 0; i < 500; i++)
	{
		const uint64_t x = sample(i);
		CHECK("bswap involution", va_bits_bswap64(va_bits_bswap64(x)) == x &&
									  va_bits_bswap32(va_bits_bswap32((uint32_t)x)) == (uint32_t)x &&
									  va_bits_bswap16(va_bits_bswap16((uint16_t)x)) == (uint16_t)x);
		CHECK("bswap64 halves", va_bits_bswap64(x) == ((uint64_t)va_bits_bswap32((uint32_t)x) << 32 |
													   va_bits_bswap32((uint32_t)(x >> 32))));
	}
	printf("%-32s passed\n", "test_bswap");
	return 0;
}

static int
test_load_store(void)
{
	const unsigned char bytes[9] = {0xFF, 1, 2, 3, 4, 5, 6, 7, 8};
	const unsigned char *p = bytes + 1; /* deliberately misaligned for the wider loads */
	CHECK("load_le16", va_bits_load_le16(p) == 0x0201);
	CHECK("load_be16", va_bits_load_be16(p) == 0x0102);
	CHECK("load_le32", va_bits_load_le32(p) == 0x04030201u);
	CHECK("load_be32", va_bits_load_be32(p) == 0x01020304u);
	CHECK("load_le64", va_bits_load_le64(p) == 0x0807060504030201ULL);
	CHECK("load_be64", va_bits_load_be64(p) == 0x0102030405060708ULL);
	CHECK("high bytes", va_bits_load_le32("\xFF\xFF\xFF\xFF") == 0xFFFFFFFFu &&
							va_bits_load_be64("\x80\0\0\0\0\0\0\x01") == 0x8000000000000001ULL &&
							va_bits_load_le16("\x00\x80") == 0x8000);

	for (unsigned i = 0; i < 500; i++)
	{
		const uint64_t x = sample(i);
		unsigned char buf[10];
		memset(buf, 0xAA, sizeof buf);
		va_bits_store_le64(buf + 1, x);
		CHECK("store_le64",
			  va_bits_load_le64(buf + 1) == x && buf[0] == 0xAA && buf[9] == 0xAA && buf[1] == (x & 0xFF));
		va_bits_store_be64(buf + 1, x);
		CHECK("store_be64",
			  va_bits_load_be64(buf + 1) == x && buf[0] == 0xAA && buf[9] == 0xAA && buf[8] == (x & 0xFF));
		CHECK("be is bswap of le", va_bits_load_be64(buf + 1) == va_bits_bswap64(va_bits_load_le64(buf + 1)));
		va_bits_store_le32(buf + 1, (uint32_t)x);
		CHECK("store_le32", va_bits_load_le32(buf + 1) == (uint32_t)x);
		va_bits_store_be32(buf + 1, (uint32_t)x);
		CHECK("store_be32", va_bits_load_be32(buf + 1) == (uint32_t)x);
		va_bits_store_le16(buf + 1, (uint16_t)x);
		CHECK("store_le16", va_bits_load_le16(buf + 1) == (uint16_t)x);
		va_bits_store_be16(buf + 1, (uint16_t)x);
		CHECK("store_be16", va_bits_load_be16(buf + 1) == (uint16_t)x);
	}
	printf("%-32s passed\n", "test_load_store");
	return 0;
}

static uint64_t
ref_extract(uint64_t x, unsigned pos, unsigned width)
{
	uint64_t r = 0;
	for (unsigned i = 0; i < width; i++)
	{
		r |= ((x >> (pos + i)) & 1) << i;
	}
	return r;
}

static uint64_t
ref_insert(uint64_t x, unsigned pos, unsigned width, uint64_t v)
{
	for (unsigned i = 0; i < width; i++)
	{
		x &= ~((uint64_t)1 << (pos + i));
		x |= ((v >> i) & 1) << (pos + i);
	}
	return x;
}

static int
test_bit_fields(void)
{
	CHECK("mask", va_bits_mask64(0) == 0 && va_bits_mask64(1) == 1 && va_bits_mask64(63) == 0x7FFFFFFFFFFFFFFFULL &&
					  va_bits_mask64(64) == ~(uint64_t)0);
	const uint64_t x = 0xABCDEF0123456789ULL;
	CHECK("extract known", va_bits_extract64(x, 0, 64) == x && va_bits_extract64(x, 60, 4) == 0xA &&
							   va_bits_extract64(x, 4, 8) == 0x78 && va_bits_extract64(x, 64, 0) == 0 &&
							   va_bits_extract64(x, 0, 0) == 0);
	CHECK("insert known", va_bits_insert64(0, 8, 8, 0xFF) == 0xFF00 &&
							  va_bits_insert64(~(uint64_t)0, 8, 8, 0) == ~(uint64_t)0xFF00 &&
							  va_bits_insert64(0, 4, 4, 0xFFF) == 0xF0 && va_bits_insert64(x, 0, 64, 7) == 7 &&
							  va_bits_insert64(x, 64, 0, 7) == x && va_bits_insert64(x, 3, 0, 7) == x);
	for (unsigned i = 0; i < 300; i++)
	{
		const uint64_t v = sample(i);
		for (unsigned pos = 0; pos <= 64; pos += 1)
		{
			const unsigned width = (unsigned)(rng() % (64 - pos + 1));
			const uint64_t y = sample(i + 1);
			CHECK("extract ref", va_bits_extract64(v, pos, width) == ref_extract(v, pos, width));
			CHECK("insert ref", va_bits_insert64(v, pos, width, y) == ref_insert(v, pos, width, y));
			CHECK("insert/extract",
				  va_bits_extract64(va_bits_insert64(v, pos, width, y), pos, width) == (y & va_bits_mask64(width)));
		}
	}
	for (unsigned b = 0; b < 64; b++)
	{
		const uint64_t bit = (uint64_t)1 << b;
		CHECK("test", va_bits_test64(bit, b) && !va_bits_test64(~bit, b));
		CHECK("set", va_bits_set64(0, b) == bit && va_bits_set64(bit, b) == bit);
		CHECK("clear", va_bits_clear64(~(uint64_t)0, b) == ~bit && va_bits_clear64(0, b) == 0);
		CHECK("toggle", va_bits_toggle64(0, b) == bit && va_bits_toggle64(bit, b) == 0);
	}
	printf("%-32s passed\n", "test_bit_fields");
	return 0;
}

/* ---- bitset ---- */

/* Every bit past nbits, inside the allocation, must be zero: the invariant growing relies on. */
static bool
tail_clean(const va_bits_set_t *s)
{
	for (size_t i = s->nbits; i < s->cap * 64; i++)
	{
		if ((s->words[i / 64] >> (i % 64)) & 1)
		{
			return false;
		}
	}
	return true;
}

static int
test_set_basic(void)
{
	va_bits_set_t s;
	va_bits_set_init(&s);
	CHECK("empty", s.nbits == 0 && s.words == NULL && va_bits_set_count(&s) == 0 && !va_bits_set_next(&s, 0, NULL));
	CHECK("resize", va_bits_set_resize(&s, 130));
	CHECK("zeroed", s.nbits == 130 && s.nwords == 3 && va_bits_set_count(&s) == 0);

	const size_t marks[] = {0, 63, 64, 129};
	for (size_t i = 0; i < 4; i++)
	{
		va_bits_set_put(&s, marks[i]);
	}
	CHECK("count", va_bits_set_count(&s) == 4);
	CHECK("get", va_bits_set_get(&s, 0) && va_bits_set_get(&s, 63) && va_bits_set_get(&s, 64) &&
					 va_bits_set_get(&s, 129) && !va_bits_set_get(&s, 1) && !va_bits_set_get(&s, 65) &&
					 !va_bits_set_get(&s, 128));

	size_t at = 99;
	CHECK("next 0", va_bits_set_next(&s, 0, &at) && at == 0);
	CHECK("next 1", va_bits_set_next(&s, 1, &at) && at == 63);
	CHECK("next 63", va_bits_set_next(&s, 63, &at) && at == 63);
	CHECK("next 64", va_bits_set_next(&s, 64, &at) && at == 64);
	CHECK("next 65", va_bits_set_next(&s, 65, &at) && at == 129);
	CHECK("next 129", va_bits_set_next(&s, 129, NULL));
	at = 99;
	CHECK("next end", !va_bits_set_next(&s, 130, &at) && !va_bits_set_next(&s, 1000, &at) && at == 99);

	size_t seen[8];
	size_t n = 0;
	for (size_t i = 0; va_bits_set_next(&s, i, &i); i++)
	{
		seen[n++] = i;
	}
	CHECK("iterate", n == 4 && seen[0] == 0 && seen[1] == 63 && seen[2] == 64 && seen[3] == 129);

	va_bits_set_flip(&s, 63);
	va_bits_set_flip(&s, 5);
	va_bits_set_unset(&s, 129);
	CHECK("flip/unset", !va_bits_set_get(&s, 63) && va_bits_set_get(&s, 5) && !va_bits_set_get(&s, 129) &&
							va_bits_set_count(&s) == 3);

	va_bits_set_fill(&s);
	CHECK("fill", va_bits_set_count(&s) == 130 && tail_clean(&s) && s.words[2] == 3);
	va_bits_set_clear(&s);
	CHECK("clear", va_bits_set_count(&s) == 0);
	va_bits_set_free(&s);
	CHECK("free", s.words == NULL && s.nbits == 0 && s.cap == 0);
	va_bits_set_free(&s); /* twice is fine */

	/* a multiple of 64 has no partial word */
	CHECK("resize 128", va_bits_set_resize(&s, 128));
	va_bits_set_fill(&s);
	CHECK("fill 128", va_bits_set_count(&s) == 128 && s.nwords == 2);
	va_bits_set_free(&s);
	printf("%-32s passed\n", "test_set_basic");
	return 0;
}

static int
test_set_resize(void)
{
	va_bits_set_t s;
	va_bits_set_init(&s);
	CHECK("resize 0", va_bits_set_resize(&s, 0) && s.words == NULL && s.nwords == 0);
	CHECK("resize 200", va_bits_set_resize(&s, 200));
	va_bits_set_put(&s, 5);
	va_bits_set_put(&s, 100);
	va_bits_set_put(&s, 199);

	/* shrinking drops bits, never fails, keeps the memory */
	const size_t cap = s.cap;
	CHECK("shrink 50", va_bits_set_resize(&s, 50) && s.nwords == 1 && s.cap == cap);
	CHECK("shrink keeps", va_bits_set_count(&s) == 1 && va_bits_set_get(&s, 5) && tail_clean(&s));
	CHECK("grow 200", va_bits_set_resize(&s, 200) && s.cap == cap);
	CHECK("grow sees zeros", va_bits_set_count(&s) == 1 && !va_bits_set_get(&s, 100) && !va_bits_set_get(&s, 199));

	va_bits_set_fill(&s);
	CHECK("shrink 70", va_bits_set_resize(&s, 70) && va_bits_set_count(&s) == 70 && tail_clean(&s));
	CHECK("same size", va_bits_set_resize(&s, 70) && va_bits_set_count(&s) == 70);
	CHECK("shrink 64", va_bits_set_resize(&s, 64) && va_bits_set_count(&s) == 64 && s.nwords == 1 && tail_clean(&s));
	CHECK("shrink 0",
		  va_bits_set_resize(&s, 0) && s.nbits == 0 && s.nwords == 0 && va_bits_set_count(&s) == 0 && tail_clean(&s));
	CHECK("regrow", va_bits_set_resize(&s, 64) && va_bits_set_count(&s) == 0);

	/* growing past the allocation keeps the bits and zeroes the rest */
	va_bits_set_put(&s, 63);
	CHECK("grow 1000", va_bits_set_resize(&s, 1000) && s.nwords == 16);
	CHECK("grow keeps", va_bits_set_get(&s, 63) && va_bits_set_count(&s) == 1 && tail_clean(&s));
	va_bits_set_free(&s);
	printf("%-32s passed\n", "test_set_resize");
	return 0;
}

static int
test_set_random(void)
{
	enum
	{
		N = 777
	};
	bool model[N] = {false};
	va_bits_set_t s;
	va_bits_set_init(&s);
	CHECK("resize", va_bits_set_resize(&s, N));
	for (unsigned step = 0; step < 5000; step++)
	{
		const size_t i = (size_t)(rng() % N);
		switch (rng() % 3)
		{
		case 0:
			va_bits_set_put(&s, i);
			model[i] = true;
			break;
		case 1:
			va_bits_set_unset(&s, i);
			model[i] = false;
			break;
		default:
			va_bits_set_flip(&s, i);
			model[i] = !model[i];
			break;
		}
	}
	size_t count = 0;
	size_t from = 0;
	for (size_t i = 0; i < N; i++)
	{
		CHECK("agrees", va_bits_set_get(&s, i) == model[i]);
		count += model[i];
		if (model[i])
		{
			size_t at;
			CHECK("next hits", va_bits_set_next(&s, from, &at) && at == i);
			from = i + 1;
		}
	}
	CHECK("count", va_bits_set_count(&s) == count);
	CHECK("no more", !va_bits_set_next(&s, from, NULL));
	va_bits_set_free(&s);
	printf("%-32s passed\n", "test_set_random");
	return 0;
}

/* Nothing may return between creating the arena and destroying it, so the checks come last. */
static int
test_set_arena(void)
{
	va_arena_t *arena = va_arena_create_reserve((size_t)1 << 24, 0);
	CHECK("arena", arena != NULL);
	va_bits_set_t s;
	va_bits_set_init(&s);
	va_bits_set_use_arena(&s, arena);
	bool grown = va_bits_set_resize(&s, 1000);
	va_bits_set_put(&s, 999);
	grown = grown && va_bits_set_resize(&s, 100000) && va_bits_set_get(&s, 999) && va_bits_set_count(&s) == 1;
	const size_t used = va_arena_used_size(arena);
	va_bits_set_free(&s);
	const bool emptied = s.words == NULL && s.nbits == 0 && s.cap == 0 && s.arena == arena;
	const bool untouched = va_arena_used_size(arena) == used;
	const bool reused = va_bits_set_resize(&s, 10) && va_bits_set_count(&s) == 0;
	va_bits_set_free(&s);
	va_arena_destroy(&arena);
	CHECK("grow", grown && used >= 100000 / 8);
	CHECK("free empties", emptied && untouched);
	CHECK("reuse", reused);
	printf("%-32s passed\n", "test_set_arena");
	return 0;
}

static int
test_set_arena_exhausted(void)
{
	va_arena_t *arena = va_arena_create(256);
	CHECK("arena", arena != NULL);
	va_bits_set_t s;
	va_bits_set_init(&s);
	va_bits_set_use_arena(&s, arena);
	const bool fits = va_bits_set_resize(&s, 64);
	va_bits_set_put(&s, 7);
	const bool refused = !va_bits_set_resize(&s, (size_t)1 << 20);
	const bool unchanged = s.nbits == 64 && s.nwords == 1 && va_bits_set_get(&s, 7) && va_bits_set_count(&s) == 1;
	va_bits_set_free(&s);
	va_arena_destroy(&arena);
	CHECK("fits", fits);
	CHECK("too big", refused);
	CHECK("unchanged", unchanged);
	printf("%-32s passed\n", "test_set_arena_exhausted");
	return 0;
}

static int
test_version(void)
{
	CHECK("version", strcmp(VA_BITS_VERSION, "0.1.0") == 0 && VA_BITS_VERSION_MAJOR == 0 &&
						 VA_BITS_VERSION_MINOR == 1 && VA_BITS_VERSION_PATCH == 0);
	printf("%-32s passed\n", "test_version");
	return 0;
}

int
main(void)
{
	int (*tests[])(void) = {test_count_bits, test_rotate,	  test_pow2_log2,			test_bswap,
							test_load_store, test_bit_fields, test_set_basic,			test_set_resize,
							test_set_random, test_set_arena,  test_set_arena_exhausted, test_version};
	size_t failed = 0;
	for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
	{
		failed += tests[i]() != 0;
	}
	printf("\nTests completed: %zu passed, %zu failed.\n", sizeof tests / sizeof tests[0] - failed, failed);
	return failed ? 1 : 0;
}

#endif // VA_TEST_BITS_H
