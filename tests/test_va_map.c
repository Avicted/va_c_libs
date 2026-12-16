// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#define VA_MAP_ARENA
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_MAP_IMPLEMENTATION
#include "va_map.h"

#include <stdint.h>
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

static int
get_int(va_map_t *m, uint32_t key, int missing)
{
	int *v = (int *)va_map_get(m, &key);
	return v != NULL ? *v : missing;
}

static bool
put_int(va_map_t *m, uint32_t key, int val)
{
	return va_map_put(m, &key, &val);
}

static int
test_empty_map(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	uint32_t k = 1;
	CHECK("empty get", va_map_get(&m, &k) == NULL);
	CHECK("empty del", !va_map_del(&m, &k));
	void *key = NULL;
	void *val = NULL;
	size_t it = 0;
	CHECK("empty iterate", !va_map_next(&m, &it, &key, &val));
	va_map_clear(&m);
	va_map_free(&m);
	CHECK("empty state", m.len == 0 && m.cap == 0 && m.ctrl == NULL);
	printf("%-32s passed\n", "test_empty_map");
	return 0;
}

static int
test_put_get_overwrite_del(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	CHECK("put", put_int(&m, 1, 100) && put_int(&m, 2, 200) && m.len == 2);
	CHECK("get", get_int(&m, 1, -1) == 100 && get_int(&m, 2, -1) == 200 && get_int(&m, 3, -1) == -1);
	CHECK("overwrite", put_int(&m, 1, 111) && m.len == 2 && get_int(&m, 1, -1) == 111);
	uint32_t k = 1;
	CHECK("del", va_map_del(&m, &k) && m.len == 1 && get_int(&m, 1, -1) == -1);
	CHECK("del again", !va_map_del(&m, &k));
	CHECK("other survives", get_int(&m, 2, -1) == 200);

	// The returned pointer writes through.
	int *v = (int *)va_map_get(&m, &(uint32_t){2});
	CHECK("get pointer", v != NULL);
	*v = 5;
	CHECK("write through", get_int(&m, 2, -1) == 5);
	va_map_free(&m);
	printf("%-32s passed\n", "test_put_get_overwrite_del");
	return 0;
}

static int
test_many_entries_and_growth(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	for (uint32_t i = 0; i < 5000; i++)
	{
		CHECK("put", put_int(&m, i * 7919u, (int)i));
	}
	CHECK("len", m.len == 5000);
	CHECK("load factor", m.len <= m.cap - m.cap / 4 && (m.cap & (m.cap - 1)) == 0);
	for (uint32_t i = 0; i < 5000; i++)
	{
		CHECK("get", get_int(&m, i * 7919u, -1) == (int)i);
	}
	for (uint32_t i = 0; i < 5000; i += 2)
	{
		uint32_t k = i * 7919u;
		CHECK("del evens", va_map_del(&m, &k));
	}
	CHECK("len after del", m.len == 2500);
	for (uint32_t i = 0; i < 5000; i++)
	{
		CHECK("odds stay", get_int(&m, i * 7919u, -1) == (i % 2 ? (int)i : -1));
	}
	va_map_free(&m);
	printf("%-32s passed\n", "test_many_entries_and_growth");
	return 0;
}

// Every key lands in the same few slots, so deletion must repair long probe chains.
static uint64_t
clustered_hash(const void *key, size_t key_size)
{
	(void)key_size;
	uint32_t k;
	memcpy(&k, key, sizeof k);
	return k % 3;
}

static int
test_deletion_with_collisions(void)
{
	enum
	{
		N = 200
	};
	int model[N];
	bool present[N];
	memset(present, 0, sizeof present);
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), clustered_hash, NULL);

	uint32_t state = 12345;
	for (int step = 0; step < 20000; step++)
	{
		state = state * 1664525u + 1013904223u;
		uint32_t key = (state >> 8) % N;
		if ((state >> 4) % 3 == 0)
		{
			bool had = present[key];
			CHECK("del result", va_map_del(&m, &key) == had);
			present[key] = false;
		}
		else
		{
			CHECK("put", put_int(&m, key, step));
			model[key] = step;
			present[key] = true;
		}
		if (step % 500 == 0)
		{
			size_t count = 0;
			for (uint32_t i = 0; i < N; i++)
			{
				CHECK("model", get_int(&m, i, -1) == (present[i] ? model[i] : -1));
				count += present[i];
			}
			CHECK("model len", m.len == count);
		}
	}
	va_map_free(&m);
	printf("%-32s passed\n", "test_deletion_with_collisions");
	return 0;
}

static int
test_iteration(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	for (uint32_t i = 0; i < 100; i++)
	{
		CHECK("put", put_int(&m, i, (int)i * 2));
	}
	bool seen[100];
	memset(seen, 0, sizeof seen);
	size_t count = 0;
	size_t it = 0;
	void *key = NULL;
	void *val = NULL;
	while (va_map_next(&m, &it, &key, &val))
	{
		uint32_t k;
		memcpy(&k, key, sizeof k);
		CHECK("key range", k < 100 && !seen[k]);
		CHECK("value", *(int *)val == (int)k * 2);
		seen[k] = true;
		count++;
	}
	CHECK("visited all", count == 100);

	it = 0;
	count = 0;
	while (va_map_next(&m, &it, NULL, NULL))
	{
		count++;
	}
	CHECK("null outputs", count == 100);
	va_map_free(&m);
	printf("%-32s passed\n", "test_iteration");
	return 0;
}

static int
test_clear_free_reuse(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	for (uint32_t i = 0; i < 50; i++)
	{
		CHECK("put", put_int(&m, i, 1));
	}
	size_t cap = m.cap;
	va_map_clear(&m);
	CHECK("clear", m.len == 0 && m.cap == cap && get_int(&m, 3, -1) == -1);
	CHECK("reuse after clear", put_int(&m, 3, 9) && get_int(&m, 3, -1) == 9);
	va_map_free(&m);
	CHECK("free", m.len == 0 && m.cap == 0 && m.keys == NULL && m.vals == NULL);
	CHECK("reuse after free", put_int(&m, 4, 8) && get_int(&m, 4, -1) == 8);
	va_map_free(&m);
	printf("%-32s passed\n", "test_clear_free_reuse");
	return 0;
}

static int
test_reserve(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	bool reserved = va_map_reserve(&m, 1000);
	size_t cap = m.cap;
	bool filled = true;
	for (uint32_t i = 0; i < 1000; i++)
	{
		filled = put_int(&m, i, 0) && filled;
	}
	bool no_regrow = m.cap == cap;
	bool reserve_less = va_map_reserve(&m, 10) && m.cap == cap;
	va_map_free(&m);
	CHECK("reserve", reserved && cap - cap / 4 >= 1000);
	CHECK("put", filled);
	CHECK("no regrow", no_regrow);
	CHECK("reserve less", reserve_less);
	printf("%-32s passed\n", "test_reserve");
	return 0;
}

static int
test_set_and_null_value(void)
{
	va_map_t set;
	va_map_init(&set, sizeof(uint32_t), 0, NULL, NULL);
	uint32_t a = 5;
	uint32_t b = 6;
	CHECK("set put", va_map_put(&set, &a, NULL) && va_map_put(&set, &a, NULL) && set.len == 1);
	CHECK("set has", va_map_get(&set, &a) != NULL && va_map_get(&set, &b) == NULL);
	va_map_free(&set);

	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	CHECK("put value", put_int(&m, 1, 77));
	CHECK("null zeroes", va_map_put(&m, &(uint32_t){1}, NULL) && get_int(&m, 1, -1) == 0);
	CHECK("null on insert", va_map_put(&m, &(uint32_t){2}, NULL) && get_int(&m, 2, -1) == 0);
	va_map_free(&m);
	printf("%-32s passed\n", "test_set_and_null_value");
	return 0;
}

typedef struct
{
	uint16_t x;
	uint16_t y;
	uint32_t z;
} cell_t;

static int
test_struct_keys_and_large_values(void)
{
	typedef struct
	{
		double v[5];
		char name[9];
	} big_t;

	va_map_t m;
	va_map_init(&m, sizeof(cell_t), sizeof(big_t), NULL, NULL);
	for (uint16_t i = 0; i < 300; i++)
	{
		cell_t c = {i, (uint16_t)(i * 3), 9};
		big_t b;
		memset(&b, 0, sizeof b);
		b.v[4] = i + 0.25;
		b.name[0] = (char)('a' + i % 26);
		CHECK("put", va_map_put(&m, &c, &b));
	}
	for (uint16_t i = 0; i < 300; i++)
	{
		cell_t c = {i, (uint16_t)(i * 3), 9};
		big_t *b = (big_t *)va_map_get(&m, &c);
		CHECK("get", b != NULL && b->v[4] == i + 0.25 && b->name[0] == (char)('a' + i % 26));
		cell_t other = {i, (uint16_t)(i * 3), 10};
		CHECK("different key", va_map_get(&m, &other) == NULL);
	}
	va_map_free(&m);
	printf("%-32s passed\n", "test_struct_keys_and_large_values");
	return 0;
}

static int
test_cstr_keys(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(const char *), sizeof(int), va_map_hash_cstr, va_map_eq_cstr);
	const char *words[] = {"alpha", "beta", "gamma", "delta"};
	for (int i = 0; i < 4; i++)
	{
		CHECK("put", va_map_put(&m, (const void *)&words[i], &i));
	}
	// A different pointer with the same text finds the entry.
	char copy[] = "gamma";
	const char *lookup = copy;
	int *v = (int *)va_map_get(&m, (const void *)&lookup);
	CHECK("lookup by text", v != NULL && *v == 2);
	const char *missing = "epsilon";
	CHECK("missing", va_map_get(&m, (const void *)&missing) == NULL);
	va_map_free(&m);
	printf("%-32s passed\n", "test_cstr_keys");
	return 0;
}

static int
test_arena_mode(void)
{
	va_arena_t *arena = va_arena_create_reserve((size_t)1 << 24, 0);
	CHECK("arena", arena != NULL);
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	va_map_use_arena(&m, arena);
	bool ok = va_map_reserve(&m, 100);
	for (uint32_t i = 0; i < 1000 && ok; i++)
	{
		ok = put_int(&m, i, (int)i);
	}
	size_t used = va_arena_used_size(arena);
	bool values = true;
	for (uint32_t i = 0; i < 1000; i++)
	{
		values = values && get_int(&m, i, -1) == (int)i;
	}
	va_map_free(&m);
	bool empty = m.len == 0 && m.cap == 0;
	bool untouched = va_arena_used_size(arena) == used;
	va_arena_destroy(&arena);
	CHECK("arena put", ok);
	CHECK("arena values", values);
	CHECK("arena free", empty && untouched && used > 1000 * (sizeof(uint32_t) + sizeof(int)));
	printf("%-32s passed\n", "test_arena_mode");
	return 0;
}

static int
test_arena_exhausted(void)
{
	va_arena_t *arena = va_arena_create(256);
	CHECK("arena", arena != NULL);
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	va_map_use_arena(&m, arena);
	uint32_t i = 0;
	while (i < 10000 && put_int(&m, i, (int)i))
	{
		i++;
	}
	bool intact = true;
	for (uint32_t j = 0; j < i; j++)
	{
		intact = intact && get_int(&m, j, -1) == (int)j;
	}
	size_t len = m.len;
	va_map_free(&m);
	va_arena_destroy(&arena);
	CHECK("stopped", i > 0 && i < 10000 && len == i);
	CHECK("intact", intact);
	printf("%-32s passed\n", "test_arena_exhausted");
	return 0;
}

static int
test_overflow_guards(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	bool huge = !va_map_reserve(&m, SIZE_MAX) && m.cap == 0 && m.len == 0;
	bool survives = put_int(&m, 1, 2) && get_int(&m, 1, -1) == 2;
	va_map_free(&m);
	CHECK("huge reserve", huge);
	CHECK("map survives", survives);

	va_map_init(&m, SIZE_MAX, 1, NULL, NULL);
	bool key_wraps = !va_map_reserve(&m, 1);
	va_map_free(&m);
	va_map_init(&m, 1, SIZE_MAX, NULL, NULL);
	bool val_wraps = !va_map_reserve(&m, 1);
	va_map_free(&m);
	va_map_init(&m, SIZE_MAX / 4, 1, NULL, NULL);
	bool slots_wrap = !va_map_reserve(&m, 1);
	bool nothing = m.ctrl == NULL && m.len == 0;
	va_map_free(&m);
	CHECK("key size wraps", key_wraps);
	CHECK("value size wraps", val_wraps);
	CHECK("slots times size wraps", slots_wrap);
	CHECK("nothing allocated", nothing);
	printf("%-32s passed\n", "test_overflow_guards");
	return 0;
}

static int
test_version(void)
{
	CHECK("version", strcmp(VA_MAP_VERSION, "0.1.0") == 0 && VA_MAP_VERSION_MAJOR == 0 && VA_MAP_VERSION_MINOR == 1 &&
						 VA_MAP_VERSION_PATCH == 0);
	printf("%-32s passed\n", "test_version");
	return 0;
}

int
main(void)
{
	int (*tests[])(void) = {test_empty_map,
							test_put_get_overwrite_del,
							test_many_entries_and_growth,
							test_deletion_with_collisions,
							test_iteration,
							test_clear_free_reuse,
							test_reserve,
							test_set_and_null_value,
							test_struct_keys_and_large_values,
							test_cstr_keys,
							test_arena_mode,
							test_arena_exhausted,
							test_overflow_guards,
							test_version};
	size_t failed = 0;
	for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
	{
		failed += tests[i]() != 0;
	}
	printf("\nTests completed: %zu passed, %zu failed.\n", sizeof tests / sizeof tests[0] - failed, failed);
	return failed ? 1 : 0;
}
