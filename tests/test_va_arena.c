// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#include <stdalign.h>
#include <stdio.h>
#include <string.h>

static int
test_arena_create(void)
{
	va_arena_t *arena = va_arena_create(1024);
	if (arena == NULL)
	{
		printf("test_arena_create\t\t\tfailed\n");
		return -1;
	}
	else
	{
		printf("test_arena_create\t\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alloc(void)
{
	va_arena_t *arena = va_arena_create(1024);
	void *ptr = va_arena_alloc(arena, 128);
	if (ptr == NULL)
	{
		printf("test_arena_alloc\t\t\tfailed\n");
		return -1;
	}
	else
	{
		printf("test_arena_alloc\t\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alloc_exceed(void)
{
	va_arena_t *arena = va_arena_create(1024);
	void *ptr = va_arena_alloc(arena, 2048);

	if (ptr != NULL)
	{
		printf("test_arena_alloc_exceed\t\t\tfailed\n");
		return -1;
	}
	else
	{
		printf("test_arena_alloc_exceed\t\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alloc_aligned(void)
{
	va_arena_t *arena = va_arena_create(1024);
	void *ptr = va_arena_alloc_aligned(arena, 64, VA_ARENA_ALIGNOF(long double));
	if (ptr == NULL)
	{
		printf("test_arena_alloc_aligned\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else if (((uintptr_t)ptr) % VA_ARENA_ALIGNOF(long double) != 0)
	{
		printf("test_arena_alloc_aligned\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else
	{
		printf("test_arena_alloc_aligned\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alloc_aligned_large(void)
{
	// Verify alignment larger than alignof(max_align_t),
	// which exposes bugs where base-address misalignment is ignored.
	va_arena_t *arena = va_arena_create(2048);
	void *ptr = va_arena_alloc_aligned(arena, 1024, 32);
	if (ptr == NULL)
	{
		printf("test_arena_alloc_aligned_large\t\tfailed (NULL ptr)\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else if (((uintptr_t)ptr) % 32 != 0)
	{
		printf("test_arena_alloc_aligned_large\t\tfailed (misaligned)\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else
	{
		printf("test_arena_alloc_aligned_large\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alloc_aligned_exceed(void)
{
	va_arena_t *arena = va_arena_create(1024);
	void *ptr = va_arena_alloc_aligned(arena, 2048, VA_ARENA_ALIGNOF(double));
	if (ptr != NULL)
	{
		printf("test_arena_alloc_aligned_exceed\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else
	{
		printf("test_arena_alloc_aligned_exceed\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_destroy(void)
{
	va_arena_t *arena = va_arena_create(1024);
	va_arena_destroy(&arena);
	printf("test_arena_destroy\t\t\tpassed\n");

	if (arena != NULL)
	{
		printf("test_arena_destroy\t\t\tfailed\n");
		return -1;
	}

	return 0;
}

static int
test_arena_reset(void)
{
	va_arena_t *arena = va_arena_create(1024);
	void *ptr = va_arena_alloc(arena, 512);

	if (!ptr)
	{
		printf("test_arena_reset\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}

	int reset_result = va_arena_reset(arena);
	if (reset_result != 0)
	{
		printf("test_arena_reset\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else if (va_arena_used_size(arena) != 0)
	{
		printf("test_arena_reset\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else
	{
		printf("test_arena_reset\t\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_used_and_total_size(void)
{
	va_arena_t *arena = va_arena_create(1024);
	if (!arena)
	{
		printf("test_arena_used_and_total_size\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	if (va_arena_total_size(arena) != 1024)
	{
		printf("test_arena_used_and_total_size\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	va_arena_alloc(arena, 128);
	if (va_arena_used_size(arena) != 128)
	{
		printf("test_arena_used_and_total_size\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else
	{
		printf("test_arena_used_and_total_size\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alignment(void)
{
	va_arena_t *arena = va_arena_create(1024);
	if (!arena)
	{
		printf("test_arena_alignment\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}

	void *ptr1 = va_arena_alloc(arena, 1);
	if (!ptr1)
	{
		printf("test_arena_alignment\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}

	void *ptr2 = va_arena_alloc(arena, sizeof(double));
	if (!ptr2)
	{
		printf("test_arena_alignment\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}

	if (((uintptr_t)ptr2) % VA_ARENA_ALIGNOF(double) != 0)
	{
		printf("test_arena_alignment\t\t\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}
	else
	{
		printf("test_arena_alignment\t\t\tpassed\n");
		va_arena_destroy(&arena);
		return 0;
	}
}

static int
test_arena_alloc_aligned_invalid_alignment(void)
{
	va_arena_t *arena = va_arena_create(1024);
	if (!arena)
	{
		printf("test_arena_aligned_invalid_align\tfailed\n");
		return -1;
	}

	if (va_arena_alloc_aligned(arena, 64, 3) != NULL)
	{
		printf("test_arena_aligned_invalid_align\tfailed\n");
		va_arena_destroy(&arena);
		return -1;
	}

	printf("test_arena_aligned_invalid_align\tpassed\n");
	va_arena_destroy(&arena);
	return 0;
}

static int
test_arena_expand(void)
{
	va_arena_t *arena = va_arena_create(128);
	if (!arena)
	{
		printf("test_arena_expand_happy\t\t\tfailed (va_arena_create)\n");
		return -1;
	}

	void *ptr1 = va_arena_alloc(arena, 64);
	if (!ptr1)
	{
		printf("test_arena_expand_happy\t\t\tfailed (va_arena_alloc)\n");
		va_arena_destroy(&arena);
		return -1;
	}

	void *expand_ptr = va_arena_expand(arena, 256);
	if (!expand_ptr || va_arena_total_size(arena) != 256)
	{
		printf("test_arena_expand_happy\t\t\tfailed (va_arena_expand)\n");
		va_arena_destroy(&arena);
		return -1;
	}

	// Should still be able to allocate more after expand
	void *ptr2 = va_arena_alloc(arena, 128);
	if (!ptr2)
	{
		printf("test_arena_expand_happy\t\t\tfailed (post-expand alloc)\n");
		va_arena_destroy(&arena);
		return -1;
	}

	printf("test_arena_expand_happy\t\t\tpassed\n");
	va_arena_destroy(&arena);
	return 0;
}

static int
test_arena_expand_fail(void)
{
	va_arena_t *arena = va_arena_create(128);
	if (!arena)
	{
		printf("test_arena_expand_fail\t\t\tfailed (va_arena_create)\n");
		return -1;
	}

	// Try to shrink (should fail)
	void *expand_ptr = va_arena_expand(arena, 64);
	if (expand_ptr != NULL)
	{
		printf("test_arena_expand_fail\t\t\tfailed (shrink allowed)\n");
		va_arena_destroy(&arena);
		return -1;
	}

	// Try to expand with NULL arena (should fail)
	if (va_arena_expand(NULL, 256) != NULL)
	{
		printf("test_arena_expand_fail\t\t\tfailed (NULL arena allowed)\n");
		va_arena_destroy(&arena);
		return -1;
	}

	printf("test_arena_expand_fail\t\t\tpassed\n");
	va_arena_destroy(&arena);
	return 0;
}

// ---------- 0.4: reserved (virtual memory) arenas, temp scopes, realloc, strings ----------

static int
report(const char *name, const char *failure)
{
	if (failure)
	{
		printf("%-40s failed (%s)\n", name, failure);
		return -1;
	}
	printf("%-40s passed\n", name);
	return 0;
}

#define MB(x) ((size_t)(x) * 1024 * 1024)

static int
test_reserve_create(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(1024), 0);
	if (!arena)
	{
		return report("test_reserve_create", "va_arena_create_reserve");
	}
	if (arena->reserved < MB(1024))
	{
		fail = "reserved less than asked";
	}
	else if (va_arena_total_size(arena) == 0 || va_arena_total_size(arena) > MB(1))
	{
		fail = "first commit should be small";
	}
	else if (((uintptr_t)arena->memory & 63) != 0)
	{
		fail = "memory not 64-byte aligned";
	}
	va_arena_destroy(&arena);
	if (!fail && arena != NULL)
	{
		fail = "destroy did not clear the pointer";
	}
	if (!fail && va_arena_create_reserve(0, 0) != NULL)
	{
		fail = "zero reserve accepted";
	}
	return report("test_reserve_create", fail);
}

static int
test_reserve_grows_in_place(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(256), 64 * 1024);
	uint8_t *memory = arena->memory;
	uint32_t *first = (uint32_t *)va_arena_alloc(arena, 4096);
	for (uint32_t i = 0; i < 1024; i++)
	{
		first[i] = i * 2654435761u;
	}
	// 32 MB more, one page at a time: commits on demand, nothing moves
	for (int i = 0; i < 8192 && !fail; i++)
	{
		uint8_t *p = (uint8_t *)va_arena_alloc(arena, 4096);
		if (!p)
		{
			fail = "alloc failed while committing";
		}
		else
		{
			memset(p, 0xab, 4096);
		}
	}
	if (!fail && arena->memory != memory)
	{
		fail = "memory moved";
	}
	for (uint32_t i = 0; i < 1024 && !fail; i++)
	{
		if (first[i] != i * 2654435761u)
		{
			fail = "earlier allocation corrupted";
		}
	}
	if (!fail && va_arena_total_size(arena) < va_arena_used_size(arena))
	{
		fail = "used beyond committed";
	}
	va_arena_destroy(&arena);
	return report("test_reserve_grows_in_place", fail);
}

static int
test_reserve_exhausted(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(1), 0);
	if (va_arena_alloc(arena, MB(2)) != NULL)
	{
		fail = "allocated beyond the reservation";
	}
	else if (!va_arena_alloc(arena, MB(1) / 2))
	{
		fail = "arena unusable after a failed allocation";
	}
	else if (va_arena_alloc(arena, MB(1)) != NULL)
	{
		fail = "second allocation beyond the reservation";
	}
	va_arena_destroy(&arena);
	return report("test_reserve_exhausted", fail);
}

static int
test_reserve_expand(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(64), 0);
	uint8_t *memory = arena->memory;
	char *s = va_arena_strdup(arena, "kept");
	if (!va_arena_expand(arena, MB(8)))
	{
		fail = "expand failed";
	}
	else if (arena->memory != memory || strcmp(s, "kept"))
	{
		fail = "expand moved memory";
	}
	else if (va_arena_total_size(arena) < MB(8))
	{
		fail = "expand committed too little";
	}
	else if (va_arena_expand(arena, MB(65)) != NULL)
	{
		fail = "expanded beyond the reservation";
	}
	va_arena_destroy(&arena);
	return report("test_reserve_expand", fail);
}

static int
test_temp_scope(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(64), 0);
	char *keep = va_arena_strdup(arena, "keep");
	size_t before = va_arena_pos(arena);
	va_arena_temp_t outer = va_arena_temp_begin(arena);
	va_arena_alloc(arena, 1000);
	va_arena_temp_t inner = va_arena_temp_begin(arena);
	va_arena_alloc(arena, MB(4));
	va_arena_temp_end(inner);
	if (va_arena_pos(arena) != inner.pos)
	{
		fail = "inner scope not popped";
	}
	va_arena_temp_end(outer);
	if (!fail && va_arena_pos(arena) != before)
	{
		fail = "outer scope not popped";
	}
	if (!fail && strcmp(keep, "keep"))
	{
		fail = "allocation before the scope damaged";
	}
	// the allocation before the scope is the last one again: it can still grow in place
	if (!fail && va_arena_realloc(arena, keep, 5, 100) != keep)
	{
		fail = "last allocation not restored by temp_end";
	}
	va_arena_pop_to(arena, 0);
	if (!fail && va_arena_used_size(arena) != 0)
	{
		fail = "pop_to 0";
	}
	va_arena_destroy(&arena);
	return report("test_temp_scope", fail);
}

static int
test_alloc_zero_and_arrays(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(64), 0);
	va_arena_temp_t t = va_arena_temp_begin(arena);
	memset(va_arena_alloc(arena, 4096), 0xff, 4096);
	va_arena_temp_end(t);
	uint8_t *z = (uint8_t *)va_arena_alloc_zero(arena, 4096);
	for (int i = 0; i < 4096 && !fail; i++)
	{
		if (z[i])
		{
			fail = "va_arena_alloc_zero not zeroed";
		}
	}
	if (!fail && (!va_arena_alloc_zero(arena, 0) || !VA_ARENA_PUSH_ARRAY(arena, int, 0)))
	{
		fail = "size 0 must return a valid pointer";
	}
	double *d = VA_ARENA_PUSH_ARRAY(arena, double, 100);
	if (!fail && (!d || ((uintptr_t)d % VA_ARENA_ALIGNOF(double))))
	{
		fail = "VA_ARENA_PUSH_ARRAY alignment";
	}
	long double *ld = VA_ARENA_PUSH_ARRAY_ZERO(arena, long double, 3);
	if (!fail && (!ld || ((uintptr_t)ld % VA_ARENA_ALIGNOF(long double)) || ld[2] != 0))
	{
		fail = "VA_ARENA_PUSH_ARRAY_ZERO";
	}
	if (!fail && VA_ARENA_PUSH_ARRAY(arena, uint64_t, SIZE_MAX / 4) != NULL)
	{
		fail = "count * size overflow not caught";
	}
	struct point
	{
		int x, y;
	};
	struct point *pt = VA_ARENA_PUSH_STRUCT_ZERO(arena, struct point);
	if (!fail && (!pt || pt->x || pt->y))
	{
		fail = "VA_ARENA_PUSH_STRUCT_ZERO";
	}
	va_arena_destroy(&arena);
	return report("test_alloc_zero_and_arrays", fail);
}

static int
test_realloc(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(64), 0);
	char *a = (char *)va_arena_alloc(arena, 16);
	if (!a)
	{
		va_arena_destroy(&arena);
		return report("test_realloc", "alloc failed");
	}
	strcpy(a, "hello");
	if (va_arena_realloc(arena, a, 16, MB(2)) != a)
	{
		fail = "last allocation did not grow in place";
	}
	if (!fail && va_arena_realloc(arena, a, MB(2), 8) != a)
	{
		fail = "shrink not in place";
	}
	if (!fail && va_arena_used_size(arena) != (size_t)(a - (char *)arena->memory) + 8)
	{
		fail = "shrink did not release the tail";
	}
	char *b = va_arena_strdup(arena, "other");
	char *a2 = (char *)va_arena_realloc(arena, a, 8, 64);
	if (!fail && (a2 == a || strcmp(a2, "hello")))
	{
		fail = "non-last allocation must move with its contents";
	}
	if (!fail && strcmp(b, "other"))
	{
		fail = "moving damaged the next allocation";
	}
	char *n = (char *)va_arena_realloc(arena, NULL, 0, 10);
	if (!fail && !n)
	{
		fail = "realloc(NULL) must allocate";
	}
	// a string builder growing one byte at a time never copies
	char *sb = (char *)va_arena_realloc(arena, NULL, 0, 1);
	for (size_t len = 1; len < 100000 && !fail; len++)
	{
		if (va_arena_realloc(arena, sb, len, len + 1) != sb)
		{
			fail = "builder moved";
		}
		sb[len - 1] = 'x';
	}
	va_arena_destroy(&arena);

	// malloc'd arenas grow in place too, while the block has room
	va_arena_t *small = va_arena_create(1024);
	char *s = (char *)va_arena_alloc(small, 10);
	if (!fail && va_arena_realloc(small, s, 10, 500) != s)
	{
		fail = "malloc'd arena: no in-place growth";
	}
	if (!fail && va_arena_realloc(small, s, 500, 2048) != NULL)
	{
		fail = "malloc'd arena: grew beyond its block";
	}
	va_arena_destroy(&small);
	return report("test_realloc", fail);
}

static int
test_strings(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(64), 0);
	char *a = va_arena_strdup(arena, "pre-commit");
	char *b = va_arena_strndup(arena, "pre-commit", 3);
	char *c = va_arena_strndup(arena, "ab", 10);
	char *d = va_arena_printf(arena, "%s=%d (%zu)", "hooks", 42, (size_t)7);
	char *e = va_arena_printf(arena, "%s", "");
	char big[5000];
	memset(big, 'y', sizeof big - 1);
	big[sizeof big - 1] = 0;
	char *f = va_arena_printf(arena, "<%s>", big);
	if (!a || !b || !c || !d || !e || !f)
	{
		fail = "out of memory";
	}
	else if (strcmp(a, "pre-commit") || strcmp(b, "pre") || strcmp(c, "ab"))
	{
		fail = "strdup/strndup";
	}
	else if (strcmp(d, "hooks=42 (7)") || e[0])
	{
		fail = "printf";
	}
	else if (strlen(f) != sizeof big + 1 || f[0] != '<' || f[sizeof big] != '>')
	{
		fail = "printf longer than the commit step";
	}
	va_arena_destroy(&arena);
	return report("test_strings", fail);
}

static int
test_null_and_zero_guards(void)
{
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create(64);
	va_arena_temp_t none = va_arena_temp_begin(NULL);
	if (va_arena_create(0) != NULL || va_arena_create_reserve(0, 0) != NULL)
	{
		fail = "zero-size arena created";
	}
	else if (va_arena_alloc(NULL, 8) || va_arena_alloc(arena, 0) || va_arena_alloc_aligned(NULL, 8, 8) ||
			 va_arena_realloc(NULL, NULL, 0, 8) || va_arena_expand(NULL, 8))
	{
		fail = "NULL arena or zero size accepted";
	}
	else if (va_arena_reset(NULL) != -1 || va_arena_used_size(NULL) != 0 || va_arena_total_size(NULL) != 0 ||
			 va_arena_pos(NULL) != 0)
	{
		fail = "NULL arena queries are not 0 / -1";
	}
	else
	{
		va_arena_pop_to(NULL, 0); // no-ops, must not crash
		va_arena_temp_end(none);
		(void)va_arena_alloc(arena, 16);
		va_arena_pop_to(arena, 32); // past the used end: ignored
		if (va_arena_used_size(arena) != 16)
		{
			fail = "pop_to past the end moved the arena";
		}
	}
	va_arena_destroy(&arena);
	va_arena_destroy(&arena); // already NULL
	va_arena_destroy(NULL);
	return report("test_null_and_zero_guards", fail);
}

static int
test_reserve_limits(void)
{
	const char *fail = NULL;
	va_arena_t *tiny = va_arena_create_reserve(100, 0); // commit_step > reserve, first commit capped
	if (!tiny || va_arena_alloc(tiny, 100) == NULL)
	{
		fail = "a 100 byte reservation cannot hold 100 bytes";
	}
	else if (va_arena_create_reserve(SIZE_MAX, 0) || va_arena_create_reserve(SIZE_MAX - VA_ARENA__HEADER_SIZE, 0))
	{
		fail = "reservation size overflow accepted";
	}
	// no overflow, but more than any address space holds (SIZE_MAX / 2 is only 2 GiB on 32-bit)
	else if (va_arena_create_reserve(SIZE_MAX - ((size_t)1 << 20), 0) != NULL)
	{
		fail = "an impossible reservation succeeded";
	}
	va_arena_destroy(&tiny);

	if (!fail)
	{
		// the commit target is clamped to the reservation (commit_step 64 KiB, 100000 bytes reserved)
		va_arena_t *a = va_arena_create_reserve(100000, 0);
		if (!a || va_arena_alloc(a, 80000) == NULL)
		{
			fail = "allocation inside the reservation failed";
		}
		else if (va_arena_alloc(a, 30000) != NULL)
		{
			fail = "allocation beyond the reservation succeeded";
		}
		va_arena_destroy(&a);
	}
	return report("test_reserve_limits", fail);
}

static int
test_overflow_guards(void)
{
	const char *fail = NULL;
	// A hand-made va_arena_t whose offsets sit at the top of the address space: nothing is dereferenced.
	alignas(16) static uint8_t backing[16];
	va_arena_t fake = {SIZE_MAX, SIZE_MAX - 1, backing, 0, 0, SIZE_MAX};
	if (va_arena_alloc_aligned(&fake, 1, 4096) != NULL)
	{
		fail = "alignment padding overflow accepted";
	}
	else if (va_arena_alloc(&fake, 16) != NULL)
	{
		fail = "alloc past SIZE_MAX accepted";
	}
	else if (va_arena_alloc_array(&fake, 2, SIZE_MAX, 0) != NULL)
	{
		fail = "array size overflow accepted";
	}
	return report("test_overflow_guards", fail);
}

static int
test_asan_poisoning(void)
{
#ifdef VA_ARENA__ASAN
	const char *fail = NULL;
	va_arena_t *arena = va_arena_create_reserve(MB(64), 0);
	char *p = (char *)va_arena_alloc(arena, 32);
	if (__asan_address_is_poisoned(p) || __asan_address_is_poisoned(p + 31))
	{
		fail = "allocation poisoned";
	}
	else if (!__asan_address_is_poisoned(arena->memory + arena->used + 64))
	{
		fail = "free tail not poisoned";
	}
	va_arena_temp_t t = va_arena_temp_begin(arena);
	char *q = (char *)va_arena_alloc(arena, 64);
	va_arena_temp_end(t);
	if (!fail && !__asan_address_is_poisoned(q + 16))
	{
		fail = "popped memory not poisoned";
	}
	va_arena_destroy(&arena);
	return report("test_asan_poisoning", fail);
#else
	return report("test_asan_poisoning (not an ASan build)", NULL);
#endif
}

int
main(void)
{
	printf("va_c_arena - Arena Memory Management Tests\n\n");

	size_t success_count = 0;
	size_t error_count = 0;

	int (*tests[])(void) = {test_arena_create,
							test_arena_alloc,
							test_arena_alloc_exceed,
							test_arena_alloc_aligned,
							test_arena_alloc_aligned_large,
							test_arena_alloc_aligned_exceed,
							test_arena_alloc_aligned_invalid_alignment,
							test_arena_destroy,
							test_arena_reset,
							test_arena_used_and_total_size,
							test_arena_alignment,
							test_arena_expand,
							test_arena_expand_fail,
							test_reserve_create,
							test_reserve_grows_in_place,
							test_reserve_exhausted,
							test_reserve_expand,
							test_temp_scope,
							test_alloc_zero_and_arrays,
							test_realloc,
							test_strings,
							test_null_and_zero_guards,
							test_reserve_limits,
							test_overflow_guards,
							test_asan_poisoning};

	for (size_t i = 0; i < sizeof(tests) / sizeof(tests[0]); i++)
	{
		if (tests[i]() == 0)
		{
			success_count++;
		}
		else
		{
			error_count++;
		}
	}

	printf("\nTests completed: %zu passed, %zu failed.\n", success_count, error_count);

	return error_count ? 1 : 0;
}
