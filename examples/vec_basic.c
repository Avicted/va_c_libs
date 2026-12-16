// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <stdio.h>

#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"

typedef struct
{
	float x;
	float y;
} point_t;

typedef VA_VEC_T(point_t) point_vec_t;

int
main(void)
{
	point_vec_t points = VA_VEC_INIT;

	for (int i = 0; i < 10; i++)
	{
		point_t p = {(float)i, (float)(i * i)};
		if (!VA_VEC_PUSH(&points, p))
		{
			fprintf(stderr, "out of memory\n");
			return 1;
		}
	}

	// Ordered removal keeps the sequence (VA_VEC_SWAP_REMOVE is the O(1) alternative).
	VA_VEC_REMOVE(&points, 0);

	for (size_t i = 0; i < points.len; i++)
	{
		printf("point %zu: (%.0f, %.0f)\n", i, (double)points.data[i].x, (double)points.data[i].y);
	}

	point_t last = VA_VEC_POP(&points);
	printf("popped (%.0f, %.0f), %zu left\n", (double)last.x, (double)last.y, points.len);

	VA_VEC_DESTROY(&points);
	return 0;
}
