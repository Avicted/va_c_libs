// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <stdio.h>

#define VA_DSP_IMPLEMENTATION
#include "va_dsp.h"

enum
{
	FRAMES = 6
};

// Interleaved 16-bit stereo in, float processing, interleaved 16-bit stereo out: place a mono
// voice in the stereo field, mix it over a quiet music bed, and keep the result from clipping.
int
main(void)
{
	const int16_t music_pcm[FRAMES * 2] = {1000, -1000, 2000, -2000, 3000, -3000,
										   4000, -4000, 5000, -5000, 6000, -6000};
	const int16_t voice_pcm[FRAMES] = {20000, 30000, 32767, 30000, 20000, 10000};

	float music[FRAMES * 2];
	va_dsp_s16_to_f32(music_pcm, music, FRAMES * 2);
	float voice[FRAMES];
	va_dsp_s16_to_f32(voice_pcm, voice, FRAMES);

	// Split the music into planes, mix the voice into each at its pan gains, put them back together.
	float left[FRAMES];
	float right[FRAMES];
	float *const planes[2] = {left, right};
	va_dsp_deinterleave(music, planes, 2, FRAMES);

	float gain_left;
	float gain_right;
	va_dsp_pan(-0.4f, &gain_left, &gain_right);
	const float voice_gain = va_dsp_db_to_gain(-3.0f);
	va_dsp_mix(left, voice, FRAMES, gain_left * voice_gain);
	va_dsp_mix(right, voice, FRAMES, gain_right * voice_gain);

	va_dsp_soft_clip(left, FRAMES);
	va_dsp_soft_clip(right, FRAMES);

	const float *const mixed[2] = {left, right};
	float inter[FRAMES * 2];
	va_dsp_interleave(mixed, inter, 2, FRAMES);
	int16_t out[FRAMES * 2];
	va_dsp_f32_to_s16(inter, out, FRAMES * 2);

	for (size_t i = 0; i < FRAMES; i++)
	{
		printf("frame %zu: %6d %6d\n", i, out[2 * i], out[2 * i + 1]);
	}
	printf("peak %.3f\n", (double)va_dsp_peak(inter, FRAMES * 2));
	return !(va_dsp_peak(inter, FRAMES * 2) <= 1.0f);
}
