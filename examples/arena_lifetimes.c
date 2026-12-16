// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Two arena lifetimes, the pattern most programs want:
 *
 *   permanent  created once at startup, lives for the whole program, freed once at exit.
 *              Holds things that never go away: config, asset tables, the world.
 *
 *   scratch    created once too, but *cleared* every frame / loop iteration. Holds temporary
 *              data for one iteration: formatted strings, work lists, parse results.
 *
 * The point of the scratch arena: malloc/calloc/mmap/VirtualAlloc are slow, and doing them (and
 * the matching free) every iteration hurts performance. va_arena_reset() just moves the arena's
 * cursor back to the start: no system call, no per-allocation free. The memory is already
 * mapped and ready, so the next iteration reuses the same bytes. */
#include <stdio.h>

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define KB(x) ((x) * 1024)
#define MB(x) ((x) * 1024 * 1024)

#define LOOP_ITERATION_COUNT 1000000
#define PRINTED_FRAMES		 3

typedef struct
{
	const char *title;
	int width;
	int height;
} Config;

typedef struct
{
	int id;
	float x, y;
} Entity;

int
main(void)
{
	/* ---- permanent arena: whole-program lifetime ---------------------------------------- */
	va_arena_t *permanent = va_arena_create(MB(1));

	/* ---- scratch arena: one frame / iteration, sized for the worst frame ---------------- */
	va_arena_t *scratch = va_arena_create(KB(64));
	if (!permanent || !scratch)
	{
		fprintf(stderr, "Failed to create arenas\n");
		va_arena_destroy(&permanent);
		va_arena_destroy(&scratch);
		return 1;
	}

	/* Never freed individually; lives until va_arena_destroy at the end of main. */
	Config *config = VA_ARENA_PUSH_STRUCT_ZERO(permanent, Config);
	Entity *entities = VA_ARENA_PUSH_ARRAY_ZERO(permanent, Entity, 4);
	if (!config || !entities)
	{
		fprintf(stderr, "Out of memory\n");
		va_arena_destroy(&permanent);
		va_arena_destroy(&scratch);
		return 1;
	}
	config->title = va_arena_strdup(permanent, "arena lifetimes demo");
	config->width = 640;
	config->height = 480;
	for (int i = 0; i < 4; i++)
	{
		entities[i] = (Entity){.id = i, .x = (float)i * 10.0f, .y = 0.0f};
	}

	printf("%s (%dx%d), permanent arena holds %zu bytes\n\n", config->title, config->width, config->height,
		   va_arena_used_size(permanent));

	const void *first_frame_base = NULL;

	for (int frame = 0; frame < LOOP_ITERATION_COUNT; frame++)
	{
		/* Everything allocated from scratch below is valid only until the reset. */
		char *label = va_arena_printf(scratch, "frame %d of %s", frame, config->title);
		float *distances = VA_ARENA_PUSH_ARRAY(scratch, float, 4);
		if (!label || !distances)
		{
			fprintf(stderr, "Scratch arena is too small for this frame\n");
			break;
		}

		for (int i = 0; i < 4; i++)
		{
			entities[i].y += 1.5f; /* persistent state mutates in the permanent arena */
			distances[i] = entities[i].x + entities[i].y;
		}

		if (frame == 0)
		{
			first_frame_base = label;
		}
		if (frame < PRINTED_FRAMES || frame == LOOP_ITERATION_COUNT - 1)
		{
			printf("%s: scratch used %zu bytes, d[3]=%.1f, reused the same memory: %s\n", label,
				   va_arena_used_size(scratch), (double)distances[3], label == first_frame_base ? "yes" : "no");
		}

		/* End of the frame: O(1), no free, no system call. The arena is clean again. */
		va_arena_reset(scratch);
	}

	printf("\nAfter the loop: scratch used %zu bytes, permanent used %zu bytes\n", va_arena_used_size(scratch),
		   va_arena_used_size(permanent));

	/* Need a scratch *inside* a frame, e.g. in a helper? A temp scope frees just that part and
	 * leaves earlier allocations of the frame alone. */
	char *keep = va_arena_strdup(scratch, "kept for the rest of the frame");
	va_arena_temp_t temp = va_arena_temp_begin(scratch);

	char *tmp = va_arena_printf(scratch, "temporary %d", 42);

	printf("\ninside temp scope: \"%s\", used %zu bytes\n", tmp, va_arena_used_size(scratch));
	va_arena_temp_end(temp);
	printf("after temp scope:  \"%s\", used %zu bytes\n", keep, va_arena_used_size(scratch));

	va_arena_destroy(&scratch);
	va_arena_destroy(&permanent);

	return 0;
}
