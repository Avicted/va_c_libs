// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Two properties. Integer samples decoded to float and encoded again come back byte for byte. And
 * arbitrary floats (NaN, infinities, huge values) pushed through every float-to-integer conversion
 * and through filters designed from arbitrary parameters never trip the sanitizers, always stay in
 * range, and a design either fails or yields finite coefficients. */
#include "fuzz.h"

#define VA_DSP_IMPLEMENTATION
#include "va_dsp.h"

enum
{
	MAX_SAMPLES = 256
};

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	// Round trips on the raw bytes.
	if (size > 0)
	{
		float f[MAX_SAMPLES];
		uint8_t back8[MAX_SAMPLES];
		const size_t n8 = size < MAX_SAMPLES ? size : MAX_SAMPLES;
		va_dsp_u8_to_f32(data, f, n8);
		va_dsp_f32_to_u8(f, back8, n8);
		CHECK(memcmp(data, back8, n8) == 0);

		uint8_t back24[3 * MAX_SAMPLES];
		const size_t n24 = size / 3 < MAX_SAMPLES ? size / 3 : MAX_SAMPLES;
		va_dsp_s24le_to_f32(data, f, n24);
		va_dsp_f32_to_s24le(f, back24, n24);
		CHECK(memcmp(data, back24, 3 * n24) == 0);

		int16_t pcm[MAX_SAMPLES];
		int16_t back16[MAX_SAMPLES];
		const size_t n16 = size / 2 < MAX_SAMPLES ? size / 2 : MAX_SAMPLES;
		memcpy(pcm, data, 2 * n16);
		va_dsp_s16_to_f32(pcm, f, n16);
		va_dsp_f32_to_s16(f, back16, n16);
		CHECK(memcmp(pcm, back16, 2 * n16) == 0);
	}

	// The bytes as arbitrary floats.
	float raw[MAX_SAMPLES];
	const size_t nf = size / sizeof(float) < MAX_SAMPLES ? size / sizeof(float) : MAX_SAMPLES;
	memcpy(raw, data, nf * sizeof(float));

	int16_t out16[MAX_SAMPLES];
	int32_t out32[MAX_SAMPLES];
	uint8_t out8[MAX_SAMPLES];
	uint8_t out24[3 * MAX_SAMPLES];
	va_dsp_f32_to_s16(raw, out16, nf);
	va_dsp_f32_to_s32(raw, out32, nf);
	va_dsp_f32_to_u8(raw, out8, nf);
	va_dsp_f32_to_s24le(raw, out24, nf);

	float clipped[MAX_SAMPLES];
	memcpy(clipped, raw, nf * sizeof(float));
	va_dsp_clip(clipped, nf);
	for (size_t i = 0; i < nf; i++)
	{
		CHECK(clipped[i] >= -1.0f && clipped[i] <= 1.0f);
	}
	memcpy(clipped, raw, nf * sizeof(float));
	va_dsp_soft_clip(clipped, nf);
	for (size_t i = 0; i < nf; i++)
	{
		CHECK(clipped[i] >= -1.0f && clipped[i] <= 1.0f);
	}

	// A filter designed from arbitrary parameters.
	if (size >= 17)
	{
		float p[4];
		memcpy(p, data + size - 16, sizeof p);
		va_dsp_biquad_t bq;
		va_dsp_biquad_init(&bq);
		const va_dsp_biquad_type_t type = (va_dsp_biquad_type_t)(data[size - 17] % 9);
		if (va_dsp_biquad_design(&bq, type, p[0], p[1], p[2], p[3]))
		{
			CHECK(isfinite(bq.b0) && isfinite(bq.b1) && isfinite(bq.b2) && isfinite(bq.a1) && isfinite(bq.a2));
		}
		else
		{
			CHECK(bq.b0 == 1.0f && bq.b1 == 0.0f && bq.a1 == 0.0f);
		}
		va_dsp_smooth_t sm;
		if (va_dsp_smooth_init(&sm, p[0], p[1], p[2]))
		{
			CHECK(sm.coef >= 0.0f && sm.coef <= 1.0f);
		}
	}
	return 0;
}
