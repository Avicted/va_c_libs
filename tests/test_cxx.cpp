// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Compiled as C++ by `make test-cxx`: the headers and their implementations must build and work
 * when a C++ translation unit (a game engine, say) includes them. */
#include <cstdio>
#include <cstring>

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STR_IMPLEMENTATION
#include "va_string.h"

#define VA_HASH_IMPLEMENTATION
#include "va_hash.h"

#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"

#define VA_DSP_IMPLEMENTATION
#include "va_dsp.h"

#define VA_TEST_IMPLEMENTATION
#include "va_test.h"

#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"

#define VA_MAP_IMPLEMENTATION
#include "va_map.h"

static void
harness_case(va_test_t *t)
{
	VA_TEST_INT_EQ(t, 2 + 2, 4);
	VA_TEST_STR_EQ(t, "va", "va");
	VA_TEST_NULL(t, nullptr);
}

int
main()
{
	va_arena_t *arena = va_arena_create(1024);
	if (arena == nullptr)
	{
		return 1;
	}
	char *p = va_arena_strdup(arena, "arena");
	int ok = p != nullptr && std::strcmp(p, "arena") == 0;
	va_arena_destroy(&arena);

	va_str_builder_t b = va_str_builder();
	ok = ok && va_str_append(&b, VA_STR_LIT("  va_string  ")) &&
		 va_str_eq(va_str_trim(va_str_view(&b)), VA_STR_LIT("va_string"));
	va_str_builder_free(&b);

	ok = ok && va_hash_fnv1a32("a", 1) == 0xE40C292Cu && va_hash_bytes("a", 1, 0) == va_hash_bytes("a", 1, 0);

	VA_VEC_T(int) vec = VA_VEC_INIT;
	ok = ok && VA_VEC_PUSH(&vec, 1) && VA_VEC_PUSH(&vec, 2) && VA_VEC_POP(&vec) == 2 && vec.len == 1;
	VA_VEC_DESTROY(&vec);

	va_map_t map;
	va_map_init(&map, sizeof(int), sizeof(int), NULL, NULL);
	int key = 4;
	int value = 16;
	ok = ok && va_map_put(&map, &key, &value);
	int *got = (int *)va_map_get(&map, &key);
	ok = ok && got != nullptr && *got == 16 && map.len == 1;
	va_map_free(&map);

	va_bits_set_t bits;
	va_bits_set_init(&bits);
	ok = ok && va_bits_set_resize(&bits, 100);
	va_bits_set_put(&bits, 70);
	size_t first = 0;
	ok = ok && va_bits_set_next(&bits, 0, &first) && first == 70 && va_bits_popcount32(0xF0u) == 4 &&
		 va_bits_bswap32(0x01020304u) == 0x04030201u && va_bits_next_pow2_32(5) == 8;
	va_bits_set_free(&bits);

	va_dsp_biquad_t filter;
	va_dsp_biquad_init(&filter);
	float samples[8] = {1.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f};
	int16_t pcm[8];
	ok = ok && va_dsp_biquad_design(&filter, VA_DSP_BIQUAD_LOWPASS, 48000.0f, 1000.0f, 0.7071f, 0.0f);
	va_dsp_biquad_process(&filter, samples, 8);
	va_dsp_f32_to_s16(samples, pcm, 8);
	ok = ok && pcm[0] > 0 && va_dsp_peak(samples, 8) < 1.0f;

	const va_test_case_t harness[] = {VA_TEST_CASE(harness_case)};
	ok = ok && VA_TEST_RUN(harness) == 0;

	std::puts(ok ? "test_cxx passed" : "test_cxx FAILED");
	return ok ? 0 : 1;
}
