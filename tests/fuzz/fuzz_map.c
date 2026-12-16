// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* The input is a program for the map: puts, deletes, lookups, clears and reserves, run against a
 * plain array model. Two maps run it, one with the default hash and one whose hash puts every key in
 * three buckets, so probe chains and backward-shift deletion get exercised hard. After every step
 * the map and the model must agree. */
#include "fuzz.h"

#define VA_MAP_IMPLEMENTATION
#include "va_map.h"

enum
{
	KEYS = 512
};

static uint64_t
clustered(const void *key, size_t key_size)
{
	(void)key_size;
	uint16_t k;
	memcpy(&k, key, sizeof k);
	return k % 3;
}

static void
run(va_map_t *m, const uint8_t *data, size_t size)
{
	int32_t model[KEYS];
	bool present[KEYS];
	size_t count = 0;
	memset(model, 0, sizeof model);
	memset(present, 0, sizeof present);

	for (size_t i = 0; i + 2 < size; i += 3)
	{
		const unsigned op = data[i] % 6;
		const uint16_t key = (uint16_t)((data[i + 1] | (data[i + 2] << 8)) % KEYS);
		switch (op)
		{
		case 0:
		case 1:
		{
			int32_t val = (int32_t)(i * 31 + data[i + 1]);
			CHECK(va_map_put(m, &key, &val));
			if (!present[key])
			{
				count++;
			}
			present[key] = true;
			model[key] = val;
			break;
		}
		case 2:
		case 3:
		{
			bool had = present[key];
			CHECK(va_map_del(m, &key) == had);
			if (had)
			{
				count--;
			}
			present[key] = false;
			break;
		}
		case 4:
			if (data[i + 1] < 8)
			{
				va_map_clear(m);
				memset(present, 0, sizeof present);
				count = 0;
			}
			else
			{
				CHECK(va_map_reserve(m, data[i + 1]));
			}
			break;
		default:
		{
			int32_t *v = (int32_t *)va_map_get(m, &key);
			CHECK((v != NULL) == present[key]);
			CHECK(v == NULL || *v == model[key]);
			break;
		}
		}
		CHECK(m->len == count);
	}

	/* the whole table agrees with the model, through lookups and through iteration */
	size_t seen = 0;
	size_t it = 0;
	void *k;
	void *v;
	while (va_map_next(m, &it, &k, &v))
	{
		uint16_t key;
		memcpy(&key, k, sizeof key);
		CHECK(key < KEYS && present[key] && *(int32_t *)v == model[key]);
		seen++;
	}
	CHECK(seen == count);
	for (uint16_t key = 0; key < KEYS; key++)
	{
		CHECK((va_map_get(m, &key) != NULL) == present[key]);
	}
}

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	va_map_t plain;
	va_map_init(&plain, sizeof(uint16_t), sizeof(int32_t), NULL, NULL);
	run(&plain, data, size);
	va_map_free(&plain);

	va_map_t bad;
	va_map_init(&bad, sizeof(uint16_t), sizeof(int32_t), clustered, NULL);
	run(&bad, data, size);
	va_map_free(&bad);
	return 0;
}
