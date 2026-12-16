// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#define VA_VEC_ARENA
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"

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

typedef VA_VEC_T(int) int_vec_t;

typedef struct
{
	uint8_t tag;
	double value;
	char name[5];
} item_t;
typedef VA_VEC_T(item_t) item_vec_t;

typedef VA_VEC_T(char) char_vec_t;

static int
test_zero_init_is_empty(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("empty", v.data == NULL && v.len == 0 && v.cap == 0);
	VA_VEC_CLEAR(&v);
	VA_VEC_DESTROY(&v);
	CHECK("free empty", v.data == NULL && v.len == 0 && v.cap == 0);
	printf("%-32s passed\n", "test_zero_init_is_empty");
	return 0;
}

static int
test_push_grows(void)
{
	int_vec_t v = VA_VEC_INIT;
	for (int i = 0; i < 1000; i++)
	{
		CHECK("push", VA_VEC_PUSH(&v, i * 3));
	}
	CHECK("len", v.len == 1000 && v.cap >= 1000);
	for (int i = 0; i < 1000; i++)
	{
		CHECK("value", v.data[i] == i * 3);
	}
	CHECK("first capacity", v.cap >= 4);
	VA_VEC_DESTROY(&v);
	CHECK("freed", v.data == NULL && v.len == 0 && v.cap == 0);
	CHECK("reusable", VA_VEC_PUSH(&v, 7) && v.data[0] == 7);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_push_grows");
	return 0;
}

static int
test_pop_and_last(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("push a", VA_VEC_PUSH(&v, 1));
	CHECK("push b", VA_VEC_PUSH(&v, 2));
	CHECK("last", VA_VEC_LAST(&v) == 2);
	VA_VEC_LAST(&v) = 5;
	CHECK("last is an lvalue", v.data[1] == 5);
	CHECK("pop", VA_VEC_POP(&v) == 5 && v.len == 1);
	CHECK("pop again", VA_VEC_POP(&v) == 1 && v.len == 0);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_pop_and_last");
	return 0;
}

static int
test_insert_remove(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("insert into empty", VA_VEC_INSERT(&v, 0, 10));
	CHECK("insert at end", VA_VEC_INSERT(&v, 1, 30));
	CHECK("insert middle", VA_VEC_INSERT(&v, 1, 20));
	CHECK("insert front", VA_VEC_INSERT(&v, 0, 5));
	CHECK("order", v.len == 4 && v.data[0] == 5 && v.data[1] == 10 && v.data[2] == 20 && v.data[3] == 30);
	CHECK("insert past end", !VA_VEC_INSERT(&v, 5, 99) && v.len == 4);
	CHECK("insert at len", VA_VEC_INSERT(&v, v.len, 40) && v.len == 5 && v.data[4] == 40);
	VA_VEC_REMOVE(&v, 4);

	VA_VEC_REMOVE(&v, 1);
	CHECK("remove middle", v.len == 3 && v.data[0] == 5 && v.data[1] == 20 && v.data[2] == 30);
	VA_VEC_REMOVE(&v, 2);
	CHECK("remove last", v.len == 2 && v.data[1] == 20);
	VA_VEC_REMOVE(&v, 0);
	CHECK("remove first", v.len == 1 && v.data[0] == 20);
	VA_VEC_REMOVE(&v, 0);
	CHECK("remove only", v.len == 0);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_insert_remove");
	return 0;
}

static int
test_swap_remove(void)
{
	int_vec_t v = VA_VEC_INIT;
	for (int i = 0; i < 5; i++)
	{
		CHECK("push", VA_VEC_PUSH(&v, i));
	}
	VA_VEC_SWAP_REMOVE(&v, 1);
	CHECK("swap", v.len == 4 && v.data[0] == 0 && v.data[1] == 4 && v.data[2] == 2 && v.data[3] == 3);
	VA_VEC_SWAP_REMOVE(&v, 3);
	CHECK("swap last", v.len == 3 && v.data[2] == 2);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_swap_remove");
	return 0;
}

static int
test_reserve_resize(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("reserve", VA_VEC_RESERVE(&v, 100) && v.cap >= 100 && v.len == 0);
	size_t cap = v.cap;
	CHECK("reserve less is a no-op", VA_VEC_RESERVE(&v, 10) && v.cap == cap);
	for (int i = 0; i < 100; i++)
	{
		CHECK("push", VA_VEC_PUSH(&v, i));
	}
	CHECK("no regrow", v.cap == cap);

	CHECK("shrink", VA_VEC_RESIZE(&v, 10) && v.len == 10 && v.data[9] == 9);
	CHECK("grow zeroes", VA_VEC_RESIZE(&v, 50) && v.len == 50);
	for (size_t i = 10; i < 50; i++)
	{
		CHECK("zeroed", v.data[i] == 0);
	}
	CHECK("resize same", VA_VEC_RESIZE(&v, 50) && v.len == 50);
	CHECK("resize 0", VA_VEC_RESIZE(&v, 0) && v.len == 0 && v.cap >= 50);
	VA_VEC_CLEAR(&v);
	CHECK("clear keeps storage", v.len == 0 && v.data != NULL);
	VA_VEC_DESTROY(&v);

	CHECK("resize from empty", VA_VEC_RESIZE(&v, 3) && v.len == 3 && v.data[0] == 0 && v.data[2] == 0);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_reserve_resize");
	return 0;
}

static int
test_struct_elements(void)
{
	item_vec_t v = VA_VEC_INIT;
	for (unsigned i = 0; i < 50; i++)
	{
		item_t it = {(uint8_t)i, i * 0.5, "abcd"};
		it.name[0] = (char)('a' + i % 26);
		CHECK("push struct", VA_VEC_PUSH(&v, it));
	}
	CHECK("struct fields", v.data[49].tag == 49 && v.data[49].value == 24.5 && v.data[3].name[0] == 'd');
	item_t front = {200, 1.0, "zzz"};
	CHECK("insert struct", VA_VEC_INSERT(&v, 0, front) && v.data[0].tag == 200 && v.data[1].tag == 0);
	item_t popped = VA_VEC_POP(&v);
	CHECK("pop struct", popped.tag == 49 && v.len == 50);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_struct_elements");
	return 0;
}

static int
test_push_item_evaluated_once_after_growth(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("seed", VA_VEC_PUSH(&v, 1));
	// The item reads the vector itself: it must see the storage after any reallocation.
	for (int i = 0; i < 100; i++)
	{
		CHECK("self push", VA_VEC_PUSH(&v, v.data[v.len - 1] + 1));
	}
	CHECK("sequence", v.len == 101 && v.data[100] == 101);
	int calls = 0;
	int_vec_t w = VA_VEC_INIT;
	bool pushed = VA_VEC_PUSH(&w, calls = calls + 1);
	CHECK("once", pushed && calls == 1 && w.data[0] == 1);
	VA_VEC_DESTROY(&v);
	VA_VEC_DESTROY(&w);
	printf("%-32s passed\n", "test_push_item_evaluated_once_after_growth");
	return 0;
}

static int
test_overflow_guards(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("huge reserve", !VA_VEC_RESERVE(&v, SIZE_MAX) && v.data == NULL && v.cap == 0);
	CHECK("huge reserve by bytes", !VA_VEC_RESERVE(&v, SIZE_MAX / sizeof(int) + 1) && v.cap == 0);
	CHECK("huge resize", !VA_VEC_RESIZE(&v, SIZE_MAX) && v.len == 0);
	CHECK("a vector survives", VA_VEC_PUSH(&v, 1) && v.data[0] == 1);
	VA_VEC_DESTROY(&v);

	// A capacity beyond SIZE_MAX / 2 cannot double: the request falls back to what is needed.
	int_vec_t w = VA_VEC_INIT;
	w.cap = SIZE_MAX / 2 + 1;
	CHECK("cannot double", !VA_VEC_RESERVE(&w, w.cap + 1) && w.data == NULL);
	w.cap = 0;
	printf("%-32s passed\n", "test_overflow_guards");
	return 0;
}

static int
test_arena_mode(void)
{
	va_arena_t *arena = va_arena_create_reserve((size_t)1 << 20, 0);
	CHECK("arena", arena != NULL);
	int_vec_t v = VA_VEC_INIT;
	VA_VEC_USE_ARENA(&v, arena);
	CHECK("first push", VA_VEC_PUSH(&v, 1));
	int *first = v.data;
	for (int i = 2; i <= 5000; i++)
	{
		CHECK("push", VA_VEC_PUSH(&v, i));
	}
	CHECK("grows in place", v.data == first);
	CHECK("values", v.len == 5000 && v.data[0] == 1 && v.data[4999] == 5000);
	size_t used = va_arena_used_size(arena);
	CHECK("arena holds it", used >= 5000 * sizeof(int));
	VA_VEC_DESTROY(&v);
	CHECK("free empties", v.data == NULL && v.len == 0 && v.cap == 0);
	CHECK("free leaves arena", va_arena_used_size(arena) == used);
	va_arena_destroy(&arena);
	printf("%-32s passed\n", "test_arena_mode");
	return 0;
}

static int
test_arena_exhausted(void)
{
	va_arena_t *arena = va_arena_create(64);
	CHECK("arena", arena != NULL);
	char_vec_t v = VA_VEC_INIT;
	VA_VEC_USE_ARENA(&v, arena);
	size_t pushed = 0;
	while (VA_VEC_PUSH(&v, 'x') && pushed < 1000)
	{
		pushed++;
	}
	bool intact = true;
	for (size_t i = 0; i < v.len; i++)
	{
		intact = intact && v.data[i] == 'x';
	}
	size_t len = v.len;
	VA_VEC_DESTROY(&v);
	va_arena_destroy(&arena);
	CHECK("stopped", pushed > 0 && pushed <= 64 && len >= pushed);
	CHECK("intact", intact);
	printf("%-32s passed\n", "test_arena_exhausted");
	return 0;
}

static int
test_null_arena_uses_malloc(void)
{
	int_vec_t v = VA_VEC_INIT;
	CHECK("arena field", v.arena == NULL);
	CHECK("push", VA_VEC_PUSH(&v, 3) && v.data[0] == 3);
	VA_VEC_DESTROY(&v);
	printf("%-32s passed\n", "test_null_arena_uses_malloc");
	return 0;
}

static int
test_version(void)
{
	CHECK("version", strcmp(VA_VEC_VERSION, "0.1.0") == 0 && VA_VEC_VERSION_MAJOR == 0 && VA_VEC_VERSION_MINOR == 1 &&
						 VA_VEC_VERSION_PATCH == 0);
	printf("%-32s passed\n", "test_version");
	return 0;
}

int
main(void)
{
	int (*tests[])(void) = {test_zero_init_is_empty,
							test_push_grows,
							test_pop_and_last,
							test_insert_remove,
							test_swap_remove,
							test_reserve_resize,
							test_struct_elements,
							test_push_item_evaluated_once_after_growth,
							test_overflow_guards,
							test_arena_mode,
							test_arena_exhausted,
							test_null_arena_uses_malloc,
							test_version};
	size_t failed = 0;
	for (size_t i = 0; i < sizeof tests / sizeof tests[0]; i++)
	{
		failed += tests[i]() != 0;
	}
	printf("\nTests completed: %zu passed, %zu failed.\n", sizeof tests / sizeof tests[0] - failed, failed);
	return failed ? 1 : 0;
}
