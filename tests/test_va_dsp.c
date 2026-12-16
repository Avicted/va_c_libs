// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The va_dsp suite. Filters are checked three ways: by driving sine waves through them and measuring
 * the level, against the analytic response computed from the coefficients, and against a direct
 * form I reference on random input. */
#define VA_DSP_IMPLEMENTATION
#include "va_dsp.h"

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

#define PI 3.14159265358979323846

static uint64_t rng_state = 0x9E3779B97F4A7C15ULL;

static uint64_t
rng(void)
{
	rng_state ^= rng_state << 13;
	rng_state ^= rng_state >> 7;
	rng_state ^= rng_state << 17;
	return rng_state;
}

/* Uniform in [-1, 1). */
static float
rand_sample(void)
{
	return (float)((double)(rng() >> 40) / 8388608.0 - 1.0);
}

static bool
near(double a, double b, double tol)
{
	return fabs(a - b) <= tol;
}

static bool
same(const float *a, const float *b, size_t n)
{
	for (size_t i = 0; i < n; i++)
	{
		if (a[i] != b[i])
		{
			return false;
		}
	}
	return true;
}

static bool
same_filter(const va_dsp_biquad_t *a, const va_dsp_biquad_t *b)
{
	return a->b0 == b->b0 && a->b1 == b->b1 && a->b2 == b->b2 && a->a1 == b->a1 && a->a2 == b->a2 && a->z1 == b->z1 &&
		   a->z2 == b->z2;
}

/* ---- levels ---- */

static int
test_db_gain(void)
{
	CHECK("0 dB", near((double)va_dsp_db_to_gain(0.0f), 1.0, 1e-6));
	CHECK("-6 dB", near((double)va_dsp_db_to_gain(-6.0206f), 0.5, 1e-4));
	CHECK("+20 dB", near((double)va_dsp_db_to_gain(20.0f), 10.0, 1e-4));
	CHECK("gain 2", near((double)va_dsp_gain_to_db(2.0f), 6.0206, 1e-3));
	for (int i = -120; i <= 40; i += 4)
	{
		const float db = (float)i + 0.7f;
		CHECK("inverse", near((double)va_dsp_gain_to_db(va_dsp_db_to_gain(db)), (double)db, 1e-3));
	}
	CHECK("zero is silence", va_dsp_gain_to_db(0.0f) == VA_DSP_SILENCE_DB);
	CHECK("negative is silence", va_dsp_gain_to_db(-1.0f) == VA_DSP_SILENCE_DB);
	CHECK("tiny is silence", va_dsp_gain_to_db(1e-10f) == VA_DSP_SILENCE_DB);
	CHECK("nan is silence", va_dsp_gain_to_db(NAN) == VA_DSP_SILENCE_DB);
	printf("%-32s passed\n", "test_db_gain");
	return 0;
}

static int
test_gain_mix(void)
{
	float buf[4] = {1.0f, -0.5f, 0.25f, 0.0f};
	va_dsp_gain(buf, 4, 2.0f);
	CHECK("gain", buf[0] == 2.0f && buf[1] == -1.0f && buf[2] == 0.5f && buf[3] == 0.0f);

	float ramp[8] = {1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f};
	va_dsp_gain_ramp(ramp, 8, 0.0f, 1.0f);
	CHECK("ramp start", ramp[0] == 0.0f);
	CHECK("ramp mid", near((double)ramp[4], 0.5, 1e-6));
	CHECK("ramp end", near((double)ramp[7], 0.875, 1e-6));
	/* Two consecutive blocks join without a step. */
	float a[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	float b[4] = {1.0f, 1.0f, 1.0f, 1.0f};
	va_dsp_gain_ramp(a, 4, 0.0f, 1.0f);
	va_dsp_gain_ramp(b, 4, 1.0f, 0.0f);
	CHECK("ramp join", near((double)(a[3] + 0.25f), (double)b[0], 1e-6));
	va_dsp_gain_ramp(NULL, 0, 0.0f, 1.0f);

	float dst[3] = {1.0f, 2.0f, 3.0f};
	const float src[3] = {1.0f, 1.0f, -1.0f};
	va_dsp_mix(dst, src, 3, 0.5f);
	CHECK("mix", dst[0] == 1.5f && dst[1] == 2.5f && dst[2] == 2.5f);
	va_dsp_mix(dst, src, 0, 1.0f);
	CHECK("mix n=0", dst[0] == 1.5f);
	printf("%-32s passed\n", "test_gain_mix");
	return 0;
}

static int
test_pan(void)
{
	float l = 0.0f;
	float r = 0.0f;
	va_dsp_pan(0.0f, &l, &r);
	CHECK("centre", near((double)l, 0.70710678, 1e-6) && near((double)r, 0.70710678, 1e-6));
	va_dsp_pan(-1.0f, &l, &r);
	CHECK("hard left", near((double)l, 1.0, 1e-6) && near((double)r, 0.0, 1e-6));
	va_dsp_pan(1.0f, &l, &r);
	CHECK("hard right", near((double)l, 0.0, 1e-6) && near((double)r, 1.0, 1e-6));
	va_dsp_pan(-7.0f, &l, &r);
	CHECK("clamp low", near((double)l, 1.0, 1e-6));
	va_dsp_pan(7.0f, &l, &r);
	CHECK("clamp high", near((double)r, 1.0, 1e-6));
	va_dsp_pan(NAN, &l, &r);
	CHECK("nan is centre", near((double)l, 0.70710678, 1e-6));
	for (int i = -20; i <= 20; i++)
	{
		va_dsp_pan((float)i / 20.0f, &l, &r);
		CHECK("constant power", near((double)(l * l + r * r), 1.0, 1e-5));
	}
	printf("%-32s passed\n", "test_pan");
	return 0;
}

static int
test_clip(void)
{
	float hard[6] = {0.5f, -0.5f, 3.0f, -3.0f, NAN, 1.0f};
	va_dsp_clip(hard, 6);
	CHECK("hard clip", hard[0] == 0.5f && hard[1] == -0.5f && hard[2] == 1.0f && hard[3] == -1.0f && hard[4] == 0.0f &&
						   hard[5] == 1.0f);

	float soft[7] = {0.0f, 1.5f, -1.5f, 9.0f, -9.0f, NAN, 0.01f};
	va_dsp_soft_clip(soft, 7);
	CHECK("soft limits", soft[0] == 0.0f && soft[1] == 1.0f && soft[2] == -1.0f && soft[3] == 1.0f &&
							 soft[4] == -1.0f && soft[5] == 0.0f);
	CHECK("soft unit gain", near((double)soft[6], 0.01, 1e-6));

	/* Monotonic, odd, bounded, and continuous across the knee at 1.5. */
	float prev = -1.0f;
	for (int i = -2000; i <= 2000; i++)
	{
		float y = (float)i / 1000.0f;
		va_dsp_soft_clip(&y, 1);
		CHECK("soft bounded", y >= -1.0f && y <= 1.0f);
		CHECK("soft monotonic", y >= prev - 1e-6f);
		prev = y;
	}
	float below = 1.4999f;
	float above = 1.5001f;
	va_dsp_soft_clip(&below, 1);
	va_dsp_soft_clip(&above, 1);
	CHECK("soft knee", near((double)below, (double)above, 1e-4));
	va_dsp_clip(NULL, 0);
	va_dsp_soft_clip(NULL, 0);
	printf("%-32s passed\n", "test_clip");
	return 0;
}

static int
test_peak_rms(void)
{
	const float buf[5] = {0.1f, -0.9f, 0.5f, NAN, 0.3f};
	CHECK("peak", near((double)va_dsp_peak(buf, 5), 0.9, 1e-7));
	CHECK("peak empty", va_dsp_peak(NULL, 0) == 0.0f);
	CHECK("rms empty", va_dsp_rms(NULL, 0) == 0.0f);
	const float dc[4] = {0.5f, 0.5f, -0.5f, -0.5f};
	CHECK("rms dc", near((double)va_dsp_rms(dc, 4), 0.5, 1e-7));

	float sine[4800];
	for (size_t i = 0; i < 4800; i++)
	{
		sine[i] = (float)sin(2.0 * PI * 100.0 * (double)i / 48000.0);
	}
	CHECK("rms sine", near((double)va_dsp_rms(sine, 4800), 0.70710678, 1e-4));
	CHECK("peak sine", near((double)va_dsp_peak(sine, 4800), 1.0, 1e-4));
	printf("%-32s passed\n", "test_peak_rms");
	return 0;
}

/* ---- sample formats ---- */

static int
test_u8(void)
{
	uint8_t all[256];
	float f[256];
	uint8_t back[256];
	for (size_t i = 0; i < 256; i++)
	{
		all[i] = (uint8_t)i;
	}
	va_dsp_u8_to_f32(all, f, 256);
	va_dsp_f32_to_u8(f, back, 256);
	CHECK("u8 round trip", memcmp(all, back, 256) == 0);
	CHECK("u8 zero", f[128] == 0.0f && f[0] == -1.0f);

	const float edge[5] = {1.0f, -1.0f, 5.0f, -5.0f, NAN};
	uint8_t out[5];
	va_dsp_f32_to_u8(edge, out, 5);
	CHECK("u8 clamp", out[0] == 255 && out[1] == 0 && out[2] == 255 && out[3] == 0 && out[4] == 128);
	printf("%-32s passed\n", "test_u8");
	return 0;
}

static int
test_s16(void)
{
	static int16_t all[65536];
	static float f[65536];
	static int16_t back[65536];
	for (size_t i = 0; i < 65536; i++)
	{
		all[i] = (int16_t)(i - 32768);
	}
	va_dsp_s16_to_f32(all, f, 65536);
	va_dsp_f32_to_s16(f, back, 65536);
	CHECK("s16 round trip", memcmp(all, back, sizeof all) == 0);
	CHECK("s16 range", f[0] == -1.0f && f[32768] == 0.0f && f[65535] < 1.0f);

	const float edge[7] = {1.0f, -1.0f, 5.0f, -5.0f, NAN, INFINITY, -INFINITY};
	int16_t out[7];
	va_dsp_f32_to_s16(edge, out, 7);
	CHECK("s16 clamp", out[0] == 32767 && out[1] == -32768 && out[2] == 32767 && out[3] == -32768 && out[4] == 0 &&
						   out[5] == 32767 && out[6] == -32768);

	/* Rounds to nearest rather than truncating. */
	const float near_values[4] = {0.4f / 32768.0f, 0.6f / 32768.0f, -0.4f / 32768.0f, -0.6f / 32768.0f};
	int16_t rounded[4];
	va_dsp_f32_to_s16(near_values, rounded, 4);
	CHECK("s16 rounding", rounded[0] == 0 && rounded[1] == 1 && rounded[2] == 0 && rounded[3] == -1);
	printf("%-32s passed\n", "test_s16");
	return 0;
}

static int
test_s24(void)
{
	/* Known bytes: 0x7FFFFF, 0x800000, 0x000001, 0xFFFFFF (-1), 0. */
	const uint8_t bytes[15] = {0xFF, 0xFF, 0x7F, 0x00, 0x00, 0x80, 0x01, 0x00,
							   0x00, 0xFF, 0xFF, 0xFF, 0x00, 0x00, 0x00};
	float f[5];
	va_dsp_s24le_to_f32(bytes, f, 5);
	CHECK("s24 decode", near((double)f[0], 8388607.0 / 8388608.0, 1e-9) && f[1] == -1.0f &&
							near((double)f[2], 1.0 / 8388608.0, 1e-12) && near((double)f[3], -1.0 / 8388608.0, 1e-12) &&
							f[4] == 0.0f);
	uint8_t back[15];
	va_dsp_f32_to_s24le(f, back, 5);
	CHECK("s24 round trip", memcmp(bytes, back, sizeof bytes) == 0);

	/* Every 24-bit value on a stride, plus random ones. */
	for (uint32_t v = 0; v < 0x1000000u; v += 997)
	{
		const uint8_t in[3] = {(uint8_t)(v & 0xFF), (uint8_t)((v >> 8) & 0xFF), (uint8_t)((v >> 16) & 0xFF)};
		float x;
		uint8_t out[3];
		va_dsp_s24le_to_f32(in, &x, 1);
		va_dsp_f32_to_s24le(&x, out, 1);
		CHECK("s24 stride", memcmp(in, out, 3) == 0);
	}

	const float edge[4] = {1.0f, -1.0f, 9.0f, NAN};
	uint8_t out[12];
	va_dsp_f32_to_s24le(edge, out, 4);
	CHECK("s24 clamp", out[0] == 0xFF && out[1] == 0xFF && out[2] == 0x7F && out[3] == 0x00 && out[4] == 0x00 &&
						   out[5] == 0x80 && out[6] == 0xFF && out[7] == 0xFF && out[8] == 0x7F && out[9] == 0 &&
						   out[10] == 0 && out[11] == 0);
	printf("%-32s passed\n", "test_s24");
	return 0;
}

static int
test_s32(void)
{
	const int32_t in[5] = {INT32_MIN, INT32_MAX, 0, 1 << 30, -(1 << 30)};
	float f[5];
	va_dsp_s32_to_f32(in, f, 5);
	CHECK("s32 decode", f[0] == -1.0f && f[1] == 1.0f && f[2] == 0.0f && f[3] == 0.5f && f[4] == -0.5f);

	const float edge[7] = {1.0f, -1.0f, 0.5f, -0.5f, 3.0f, NAN, -INFINITY};
	int32_t out[7];
	va_dsp_f32_to_s32(edge, out, 7);
	CHECK("s32 clamp", out[0] == INT32_MAX && out[1] == INT32_MIN && out[2] == (1 << 30) && out[3] == -(1 << 30) &&
						   out[4] == INT32_MAX && out[5] == 0 && out[6] == INT32_MIN);

	/* Within a float's resolution on the way back. */
	for (size_t i = 0; i < 1000; i++)
	{
		const int32_t v = (int32_t)rng();
		float x;
		int32_t back;
		va_dsp_s32_to_f32(&v, &x, 1);
		va_dsp_f32_to_s32(&x, &back, 1);
		CHECK("s32 near", near((double)v, (double)back, 256.0));
	}
	printf("%-32s passed\n", "test_s32");
	return 0;
}

static int
test_interleave(void)
{
	const float left[4] = {1.0f, 2.0f, 3.0f, 4.0f};
	const float right[4] = {-1.0f, -2.0f, -3.0f, -4.0f};
	const float *const planar[2] = {left, right};
	float inter[8];
	va_dsp_interleave(planar, inter, 2, 4);
	CHECK("interleave", inter[0] == 1.0f && inter[1] == -1.0f && inter[2] == 2.0f && inter[3] == -2.0f &&
							inter[6] == 4.0f && inter[7] == -4.0f);

	float l2[4];
	float r2[4];
	float *const out[2] = {l2, r2};
	va_dsp_deinterleave(inter, out, 2, 4);
	CHECK("deinterleave", same(l2, left, 4) && same(r2, right, 4));

	float mono[4];
	float *const one[1] = {mono};
	va_dsp_deinterleave(left, one, 1, 4);
	CHECK("mono", same(mono, left, 4));
	va_dsp_interleave(planar, NULL, 2, 0);
	va_dsp_deinterleave(NULL, out, 2, 0);
	printf("%-32s passed\n", "test_interleave");
	return 0;
}

/* ---- biquad ---- */

#define FS 48000.0f

/* |H(e^jw)| of the filter's coefficients, in double. */
static double
response(const va_dsp_biquad_t *bq, double freq)
{
	const double w = 2.0 * PI * freq / (double)FS;
	const double c1 = cos(w);
	const double s1 = sin(w);
	const double c2 = cos(2.0 * w);
	const double s2 = sin(2.0 * w);
	const double nr = (double)bq->b0 + (double)bq->b1 * c1 + (double)bq->b2 * c2;
	const double ni = -((double)bq->b1 * s1 + (double)bq->b2 * s2);
	const double dr = 1.0 + (double)bq->a1 * c1 + (double)bq->a2 * c2;
	const double di = -((double)bq->a1 * s1 + (double)bq->a2 * s2);
	return sqrt((nr * nr + ni * ni) / (dr * dr + di * di));
}

/* Drive a sine of `freq` through a copy of the filter and return the output amplitude (the input
 * is 1), measured by correlation over a whole number of cycles once the transient is over. */
static double
measure(const va_dsp_biquad_t *design, double freq)
{
	va_dsp_biquad_t bq = *design;
	va_dsp_biquad_reset(&bq);
	enum
	{
		SETTLE = 16000,
		MAX = 24000
	};
	const double cycles = ceil(4000.0 * freq / (double)FS);
	const size_t window = (size_t)(cycles * (double)FS / freq + 0.5);
	const size_t total = SETTLE + window;
	assert(total <= MAX);
	static float buf[MAX];
	for (size_t i = 0; i < total; i++)
	{
		buf[i] = (float)sin(2.0 * PI * freq * (double)i / (double)FS);
	}
	va_dsp_biquad_process(&bq, buf, total);
	double re = 0.0;
	double im = 0.0;
	for (size_t i = SETTLE; i < total; i++)
	{
		const double phase = 2.0 * PI * freq * (double)i / (double)FS;
		re += (double)buf[i] * sin(phase);
		im += (double)buf[i] * cos(phase);
	}
	return 2.0 * sqrt(re * re + im * im) / (double)window;
}

static bool
design(va_dsp_biquad_t *bq, va_dsp_biquad_type_t type, float freq, float q, float gain_db)
{
	va_dsp_biquad_init(bq);
	return va_dsp_biquad_design(bq, type, FS, freq, q, gain_db);
}

static int
test_biquad_shapes(void)
{
	va_dsp_biquad_t bq;
	const float butter = 0.70710678f;

	CHECK("lowpass design", design(&bq, VA_DSP_BIQUAD_LOWPASS, 1000.0f, butter, 0.0f));
	CHECK("lp corner", near(measure(&bq, 1000.0), 0.70710678, 0.01));
	CHECK("lp pass", near(measure(&bq, 20.0), 1.0, 0.01));
	CHECK("lp stop", measure(&bq, 20000.0) < 0.01);

	CHECK("highpass design", design(&bq, VA_DSP_BIQUAD_HIGHPASS, 1000.0f, butter, 0.0f));
	CHECK("hp corner", near(measure(&bq, 1000.0), 0.70710678, 0.01));
	CHECK("hp pass", near(measure(&bq, 20000.0), 1.0, 0.01));
	CHECK("hp stop", measure(&bq, 20.0) < 0.01);

	CHECK("bandpass design", design(&bq, VA_DSP_BIQUAD_BANDPASS, 1000.0f, 2.0f, 0.0f));
	CHECK("bp centre", near(measure(&bq, 1000.0), 1.0, 0.01));
	CHECK("bp low", measure(&bq, 50.0) < 0.1);
	CHECK("bp high", measure(&bq, 20000.0) < 0.1);

	CHECK("notch design", design(&bq, VA_DSP_BIQUAD_NOTCH, 1000.0f, 1.0f, 0.0f));
	CHECK("notch centre", measure(&bq, 1000.0) < 0.01);
	CHECK("notch away", near(measure(&bq, 100.0), 1.0, 0.02) && near(measure(&bq, 15000.0), 1.0, 0.02));

	CHECK("peak design", design(&bq, VA_DSP_BIQUAD_PEAK, 1000.0f, 1.0f, 6.0f));
	CHECK("peak centre", near(measure(&bq, 1000.0), (double)va_dsp_db_to_gain(6.0f), 0.02));
	CHECK("peak away", near(measure(&bq, 30.0), 1.0, 0.02) && near(measure(&bq, 20000.0), 1.0, 0.03));
	CHECK("peak cut design", design(&bq, VA_DSP_BIQUAD_PEAK, 1000.0f, 1.0f, -6.0f));
	CHECK("peak cut", near(measure(&bq, 1000.0), (double)va_dsp_db_to_gain(-6.0f), 0.02));

	CHECK("lowshelf design", design(&bq, VA_DSP_BIQUAD_LOWSHELF, 1000.0f, butter, 6.0f));
	CHECK("lowshelf low", near(measure(&bq, 30.0), (double)va_dsp_db_to_gain(6.0f), 0.03));
	CHECK("lowshelf high", near(measure(&bq, 20000.0), 1.0, 0.03));

	CHECK("highshelf design", design(&bq, VA_DSP_BIQUAD_HIGHSHELF, 1000.0f, butter, 6.0f));
	CHECK("highshelf high", near(measure(&bq, 20000.0), (double)va_dsp_db_to_gain(6.0f), 0.04));
	CHECK("highshelf low", near(measure(&bq, 30.0), 1.0, 0.03));

	CHECK("allpass design", design(&bq, VA_DSP_BIQUAD_ALLPASS, 1000.0f, 1.0f, 0.0f));
	CHECK("allpass flat", near(measure(&bq, 100.0), 1.0, 0.01) && near(measure(&bq, 1000.0), 1.0, 0.01) &&
							  near(measure(&bq, 10000.0), 1.0, 0.01));
	printf("%-32s passed\n", "test_biquad_shapes");
	return 0;
}

static int
test_biquad_response(void)
{
	/* The measured level follows the analytic response across the band, for every type. */
	for (int type = VA_DSP_BIQUAD_LOWPASS; type <= VA_DSP_BIQUAD_ALLPASS; type++)
	{
		va_dsp_biquad_t bq;
		CHECK("design", design(&bq, (va_dsp_biquad_type_t)type, 2000.0f, 1.3f, 5.0f));
		for (int k = 0; k < 9; k++)
		{
			const double f = 50.0 * pow(1.9, (double)k);
			const double expected = response(&bq, f);
			const double got = measure(&bq, f);
			CHECK("response", near(got, expected, 2e-3 * (1.0 + expected)));
		}
	}
	printf("%-32s passed\n", "test_biquad_response");
	return 0;
}

static int
test_biquad_reference(void)
{
	/* Transposed direct form II against direct form I in double, on noise. */
	va_dsp_biquad_t bq;
	CHECK("design", design(&bq, VA_DSP_BIQUAD_PEAK, 3000.0f, 0.9f, 8.0f));
	double x1 = 0.0;
	double x2 = 0.0;
	double y1 = 0.0;
	double y2 = 0.0;
	for (size_t i = 0; i < 20000; i++)
	{
		const float x = rand_sample();
		const double y = (double)bq.b0 * (double)x + (double)bq.b1 * x1 + (double)bq.b2 * x2 - (double)bq.a1 * y1 -
						 (double)bq.a2 * y2;
		x2 = x1;
		x1 = (double)x;
		y2 = y1;
		y1 = y;
		const float got = va_dsp_biquad_tick(&bq, x);
		CHECK("reference", near((double)got, y, 1e-3));
	}

	/* Blocks of any size give the same stream as single samples. */
	va_dsp_biquad_t a;
	va_dsp_biquad_t b;
	CHECK("design a", design(&a, VA_DSP_BIQUAD_LOWPASS, 800.0f, 1.0f, 0.0f));
	b = a;
	float one[1000];
	float blocks[1000];
	for (size_t i = 0; i < 1000; i++)
	{
		one[i] = rand_sample();
		blocks[i] = one[i];
	}
	for (size_t i = 0; i < 1000; i++)
	{
		one[i] = va_dsp_biquad_tick(&a, one[i]);
	}
	va_dsp_biquad_process(&b, blocks, 333);
	va_dsp_biquad_process(&b, blocks + 333, 667);
	CHECK("blocks", same(one, blocks, 1000));
	va_dsp_biquad_process(&b, NULL, 0);
	printf("%-32s passed\n", "test_biquad_reference");
	return 0;
}

static int
test_biquad_state(void)
{
	va_dsp_biquad_t bq;
	va_dsp_biquad_init(&bq);
	float pass[16];
	float copy[16];
	for (size_t i = 0; i < 16; i++)
	{
		pass[i] = rand_sample();
		copy[i] = pass[i];
	}
	va_dsp_biquad_process(&bq, pass, 16);
	CHECK("init passes through", same(pass, copy, 16));

	/* Redesigning mid-stream keeps the state; reset clears it. */
	CHECK("design", design(&bq, VA_DSP_BIQUAD_LOWPASS, 500.0f, 1.0f, 0.0f));
	float noise[100];
	for (size_t i = 0; i < 100; i++)
	{
		noise[i] = rand_sample();
	}
	va_dsp_biquad_process(&bq, noise, 100);
	const float z1 = bq.z1;
	const float z2 = bq.z2;
	CHECK("state is live", z1 != 0.0f || z2 != 0.0f);
	CHECK("redesign", va_dsp_biquad_design(&bq, VA_DSP_BIQUAD_HIGHPASS, FS, 900.0f, 1.0f, 0.0f));
	CHECK("redesign keeps state", bq.z1 == z1 && bq.z2 == z2);
	va_dsp_biquad_reset(&bq);
	CHECK("reset", bq.z1 == 0.0f && bq.z2 == 0.0f);

	/* A decaying tail never lingers as a tiny non-zero value after a block. */
	CHECK("design tail", design(&bq, VA_DSP_BIQUAD_LOWPASS, 1000.0f, 0.7f, 0.0f));
	float impulse[64] = {1.0f};
	va_dsp_biquad_process(&bq, impulse, 64);
	bool flushed = false;
	for (size_t block = 0; block < 5000; block++)
	{
		float silence[64] = {0.0f};
		va_dsp_biquad_process(&bq, silence, 64);
		CHECK("no denormal state", bq.z1 == 0.0f || fabsf(bq.z1) >= 1e-30f);
		CHECK("no denormal state 2", bq.z2 == 0.0f || fabsf(bq.z2) >= 1e-30f);
		if (bq.z1 == 0.0f && bq.z2 == 0.0f)
		{
			flushed = true;
			break;
		}
	}
	CHECK("tail reaches zero", flushed);
	printf("%-32s passed\n", "test_biquad_state");
	return 0;
}

static int
test_biquad_invalid(void)
{
	va_dsp_biquad_t bq;
	CHECK("design", design(&bq, VA_DSP_BIQUAD_LOWPASS, 1000.0f, 1.0f, 0.0f));
	bq.z1 = 0.25f;
	const va_dsp_biquad_t before = bq;

	const float nan = NAN;
	const float inf = INFINITY;
	const va_dsp_biquad_type_t lp = VA_DSP_BIQUAD_LOWPASS;
	CHECK("nan rate", !va_dsp_biquad_design(&bq, lp, nan, 1000.0f, 1.0f, 0.0f));
	CHECK("inf rate", !va_dsp_biquad_design(&bq, lp, inf, 1000.0f, 1.0f, 0.0f));
	CHECK("zero rate", !va_dsp_biquad_design(&bq, lp, 0.0f, 1000.0f, 1.0f, 0.0f));
	CHECK("negative rate", !va_dsp_biquad_design(&bq, lp, -48000.0f, 1000.0f, 1.0f, 0.0f));
	CHECK("nan freq", !va_dsp_biquad_design(&bq, lp, FS, nan, 1.0f, 0.0f));
	CHECK("zero freq", !va_dsp_biquad_design(&bq, lp, FS, 0.0f, 1.0f, 0.0f));
	CHECK("negative freq", !va_dsp_biquad_design(&bq, lp, FS, -5.0f, 1.0f, 0.0f));
	CHECK("nyquist", !va_dsp_biquad_design(&bq, lp, FS, FS / 2.0f, 1.0f, 0.0f));
	CHECK("above nyquist", !va_dsp_biquad_design(&bq, lp, FS, 30000.0f, 1.0f, 0.0f));
	CHECK("nan q", !va_dsp_biquad_design(&bq, lp, FS, 1000.0f, nan, 0.0f));
	CHECK("zero q", !va_dsp_biquad_design(&bq, lp, FS, 1000.0f, 0.0f, 0.0f));
	CHECK("negative q", !va_dsp_biquad_design(&bq, lp, FS, 1000.0f, -1.0f, 0.0f));
	CHECK("nan gain", !va_dsp_biquad_design(&bq, VA_DSP_BIQUAD_PEAK, FS, 1000.0f, 1.0f, nan));
	CHECK("inf gain", !va_dsp_biquad_design(&bq, VA_DSP_BIQUAD_PEAK, FS, 1000.0f, 1.0f, inf));
	CHECK("unknown type", !va_dsp_biquad_design(&bq, (va_dsp_biquad_type_t)99, FS, 1000.0f, 1.0f, 0.0f));
	CHECK("untouched", same_filter(&bq, &before));

	/* Gains and Qs at the edge of what a float holds: accepted with finite coefficients, or refused. */
	const float extremes[] = {1e30f, -1e30f, 1e-30f, 3e38f};
	for (size_t i = 0; i < sizeof extremes / sizeof extremes[0]; i++)
	{
		for (int type = VA_DSP_BIQUAD_LOWPASS; type <= VA_DSP_BIQUAD_ALLPASS; type++)
		{
			va_dsp_biquad_t t = before;
			const bool gain_ok = va_dsp_biquad_design(&t, (va_dsp_biquad_type_t)type, FS, 1000.0f, 1.0f, extremes[i]);
			const bool q_ok = va_dsp_biquad_design(&t, (va_dsp_biquad_type_t)type, FS, 1000.0f, extremes[i], 0.0f);
			(void)gain_ok;
			(void)q_ok;
			CHECK("finite coefficients",
				  isfinite(t.b0) && isfinite(t.b1) && isfinite(t.b2) && isfinite(t.a1) && isfinite(t.a2));
		}
	}
	printf("%-32s passed\n", "test_biquad_invalid");
	return 0;
}

/* ---- smoother ---- */

static int
test_smooth(void)
{
	va_dsp_smooth_t s;
	CHECK("init", va_dsp_smooth_init(&s, 48000.0f, 10.0f, 0.0f));
	float y = 0.0f;
	for (size_t i = 0; i < 480; i++)
	{
		y = va_dsp_smooth_tick(&s, 1.0f);
	}
	CHECK("one time constant", near((double)y, 1.0 - exp(-1.0), 2e-3));
	for (size_t i = 0; i < 4800; i++)
	{
		y = va_dsp_smooth_tick(&s, 1.0f);
	}
	CHECK("settles", near((double)y, 1.0, 1e-4));
	CHECK("falls too", va_dsp_smooth_tick(&s, 0.0f) < y);

	va_dsp_smooth_set(&s, 0.5f);
	CHECK("set", s.y == 0.5f);
	CHECK("target is fixed point", va_dsp_smooth_tick(&s, 0.5f) == 0.5f);

	CHECK("instant init", va_dsp_smooth_init(&s, 48000.0f, 0.0f, 0.25f));
	CHECK("instant", va_dsp_smooth_tick(&s, 1.0f) == 1.0f);

	CHECK("initial value", va_dsp_smooth_init(&s, 44100.0f, 5.0f, -0.75f) && s.y == -0.75f);
	const va_dsp_smooth_t before = s;
	CHECK("zero rate", !va_dsp_smooth_init(&s, 0.0f, 5.0f, 0.0f));
	CHECK("negative time", !va_dsp_smooth_init(&s, 48000.0f, -1.0f, 0.0f));
	CHECK("nan rate", !va_dsp_smooth_init(&s, NAN, 5.0f, 0.0f));
	CHECK("nan time", !va_dsp_smooth_init(&s, 48000.0f, NAN, 0.0f));
	CHECK("inf initial", !va_dsp_smooth_init(&s, 48000.0f, 5.0f, INFINITY));
	CHECK("untouched", s.coef == before.coef && s.y == before.y);
	printf("%-32s passed\n", "test_smooth");
	return 0;
}

static int
test_version(void)
{
	CHECK("version", strcmp(VA_DSP_VERSION, "0.1.0") == 0 && VA_DSP_VERSION_MAJOR == 0 && VA_DSP_VERSION_MINOR == 1 &&
						 VA_DSP_VERSION_PATCH == 0);
	printf("%-32s passed\n", "test_version");
	return 0;
}

int
main(void)
{
	int (*tests[])(void) = {test_db_gain,
							test_gain_mix,
							test_pan,
							test_clip,
							test_peak_rms,
							test_u8,
							test_s16,
							test_s24,
							test_s32,
							test_interleave,
							test_biquad_shapes,
							test_biquad_response,
							test_biquad_reference,
							test_biquad_state,
							test_biquad_invalid,
							test_smooth,
							test_version};
	size_t failed = 0;
	for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
	{
		failed += tests[i]() != 0;
	}
	printf("\nTests completed: %zu passed, %zu failed.\n", sizeof tests / sizeof tests[0] - failed, failed);
	return failed ? 1 : 0;
}
