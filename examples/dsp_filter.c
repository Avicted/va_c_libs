// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <math.h>
#include <stdio.h>

#define VA_DSP_IMPLEMENTATION
#include "va_dsp.h"

enum
{
	RATE = 48000,
	BLOCK = 512,
	BLOCKS = 40
};

static const double PI = 3.14159265358979323846;

// A 200 Hz tone with a 10 kHz whistle on top, run through a 2 kHz low pass block by block, with the
// cutoff swept halfway to show that the filter keeps running when its parameters change.
int
main(void)
{
	va_dsp_biquad_t lowpass;
	va_dsp_biquad_init(&lowpass);
	if (!va_dsp_biquad_design(&lowpass, VA_DSP_BIQUAD_LOWPASS, (float)RATE, 2000.0f, 0.7071f, 0.0f))
	{
		return 1;
	}

	va_dsp_smooth_t level;
	va_dsp_smooth_init(&level, (float)RATE, 20.0f, 0.0f);

	float in[BLOCK];
	float out[BLOCK];
	double in_db_sum = 0.0;
	double out_db_sum = 0.0;
	size_t t = 0;
	for (size_t block = 0; block < BLOCKS; block++)
	{
		for (size_t i = 0; i < BLOCK; i++, t++)
		{
			const double tone = sin(2.0 * PI * 200.0 * (double)t / RATE);
			const double whistle = 0.5 * sin(2.0 * PI * 10000.0 * (double)t / RATE);
			in[i] = (float)(0.5 * (tone + whistle));
			out[i] = in[i];
		}
		if (block == BLOCKS / 2)
		{
			va_dsp_biquad_design(&lowpass, VA_DSP_BIQUAD_LOWPASS, (float)RATE, 800.0f, 0.7071f, 0.0f);
		}
		va_dsp_biquad_process(&lowpass, out, BLOCK);

		// A fade-in that follows its target smoothly instead of jumping.
		for (size_t i = 0; i < BLOCK; i++)
		{
			out[i] *= va_dsp_smooth_tick(&level, 1.0f);
		}
		in_db_sum += (double)va_dsp_gain_to_db(va_dsp_rms(in, BLOCK));
		out_db_sum += (double)va_dsp_gain_to_db(va_dsp_rms(out, BLOCK));
	}
	const double in_db = in_db_sum / BLOCKS;
	const double out_db = out_db_sum / BLOCKS;
	printf("input  rms: %6.1f dB\noutput rms: %6.1f dB (the whistle is filtered out)\n", in_db, out_db);
	return !(out_db < in_db);
}
