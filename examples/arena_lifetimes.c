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
 * the matching free) every iteration hurts performance. arena_reset() just moves the arena's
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
	arena_t *permanent = arena_create(MB(1));

	/* ---- scratch arena: one frame / iteration, sized for the worst frame ---------------- */
	arena_t *scratch = arena_create(KB(64));
	if (!permanent || !scratch)
	{
		fprintf(stderr, "Failed to create arenas\n");
		arena_destroy(&permanent);
		arena_destroy(&scratch);
		return 1;
	}

	/* Never freed individually; lives until arena_destroy at the end of main. */
	Config *config = VA_PUSH_STRUCT_ZERO(permanent, Config);
	Entity *entities = VA_PUSH_ARRAY_ZERO(permanent, Entity, 4);
	if (!config || !entities)
	{
		fprintf(stderr, "Out of memory\n");
		arena_destroy(&permanent);
		arena_destroy(&scratch);
		return 1;
	}
	config->title = arena_strdup(permanent, "arena lifetimes demo");
	config->width = 640;
	config->height = 480;
	for (int i = 0; i < 4; i++)
	{
		entities[i] = (Entity){.id = i, .x = (float)i * 10.0f, .y = 0.0f};
	}

	printf("%s (%dx%d), permanent arena holds %zu bytes\n\n", config->title, config->width, config->height,
		   arena_used_size(permanent));

	const void *first_frame_base = NULL;

	for (int frame = 0; frame < LOOP_ITERATION_COUNT; frame++)
	{
		/* Everything allocated from scratch below is valid only until the reset. */
		char *label = arena_printf(scratch, "frame %d of %s", frame, config->title);
		float *distances = VA_PUSH_ARRAY(scratch, float, 4);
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
				   arena_used_size(scratch), (double)distances[3], label == first_frame_base ? "yes" : "no");
		}

		/* End of the frame: O(1), no free, no system call. The arena is clean again. */
		arena_reset(scratch);
	}

	printf("\nAfter the loop: scratch used %zu bytes, permanent used %zu bytes\n", arena_used_size(scratch),
		   arena_used_size(permanent));

	/* Need a scratch *inside* a frame, e.g. in a helper? A temp scope frees just that part and
	 * leaves earlier allocations of the frame alone. */
	char *keep = arena_strdup(scratch, "kept for the rest of the frame");
	arena_temp_t temp = arena_temp_begin(scratch);

	char *tmp = arena_printf(scratch, "temporary %d", 42);

	printf("\ninside temp scope: \"%s\", used %zu bytes\n", tmp, arena_used_size(scratch));
	arena_temp_end(temp);
	printf("after temp scope:  \"%s\", used %zu bytes\n", keep, arena_used_size(scratch));

	arena_destroy(&scratch);
	arena_destroy(&permanent);

	return 0;
}
