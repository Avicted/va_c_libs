// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <stdint.h>
#include <stdio.h>

#define VA_MAP_IMPLEMENTATION
#include "va_map.h"

typedef struct
{
	float hp;
	int level;
} unit_t;

int
main(void)
{
	// Integer ids to structs: the default hash and equality work on the key bytes.
	va_map_t units;
	va_map_init(&units, sizeof(uint32_t), sizeof(unit_t), NULL, NULL);

	for (uint32_t id = 100; id < 105; id++)
	{
		unit_t u = {50.0f + (float)id, (int)(id % 3)};
		if (!va_map_put(&units, &id, &u))
		{
			fprintf(stderr, "out of memory\n");
			return 1;
		}
	}

	uint32_t wanted = 102;
	unit_t *found = (unit_t *)va_map_get(&units, &wanted);
	if (found != NULL)
	{
		found->level += 10; // the pointer writes through
		printf("unit %u: hp %.0f, level %d\n", (unsigned)wanted, (double)found->hp, found->level);
	}

	wanted = 103;
	printf("removed 103: %s, %zu units left\n", va_map_del(&units, &wanted) ? "yes" : "no", units.len);

	size_t it = 0;
	void *key = NULL;
	void *val = NULL;
	float total_hp = 0.0f;
	while (va_map_next(&units, &it, &key, &val))
	{
		total_hp += ((const unit_t *)val)->hp;
	}
	printf("total hp: %.0f\n", (double)total_hp);

	va_map_free(&units);

	// Text keys: the map stores the pointer, so the strings must outlive the entries.
	va_map_t ages;
	va_map_init(&ages, sizeof(const char *), sizeof(int), va_map_hash_cstr, va_map_eq_cstr);
	const char *ada = "ada";
	int age = 36;
	if (!va_map_put(&ages, (const void *)&ada, &age))
	{
		return 1;
	}
	const char *lookup = "ada";
	printf("ada is %d\n", *(int *)va_map_get(&ages, (const void *)&lookup));
	va_map_free(&ages);
	return 0;
}
