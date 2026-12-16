// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Out-of-memory tests. Both libraries are built against a counting allocator that fails exactly one
 * chosen allocation. Every operation is swept: the 1st allocation fails, then the 2nd, ... until a
 * run makes no failing allocation at all. Each run must fail cleanly (an error return, a usable or
 * freeable object); under `make asan` / `make valgrind` a leak or a bad free on a failure path is
 * reported too. */

#include <setjmp.h>
#include <stdarg.h>
#include <stddef.h>
#include <stdlib.h>

#include <cmocka.h>
#include <string.h>

static long oom_countdown = -1; /* -1: never fail; n >= 0: the n-th allocation from now fails (once) */
static long oom_failures;		/* allocations that failed since the sweep reset it */

static int
oom_should_fail(void)
{
	if (oom_countdown < 0)
	{
		return 0;
	}
	if (oom_countdown == 0)
	{
		oom_countdown = -1;
		oom_failures++;
		return 1;
	}
	oom_countdown--;
	return 0;
}

/* Requests above this fail without being counted, the way an allocator without that much memory
 * would (and ASan aborts on absurd sizes instead of returning NULL). */
#define OOM_HUGE ((size_t)1 << 30)

static void *
oom_malloc(size_t n)
{
	return n > OOM_HUGE || oom_should_fail() ? NULL : malloc(n);
}

static void *
oom_realloc(void *p, size_t n)
{
	return n > OOM_HUGE || oom_should_fail() ? NULL : realloc(p, n);
}

#define VA_ARENA_MALLOC(sz)		oom_malloc(sz)
#define VA_ARENA_REALLOC(p, sz) oom_realloc(p, sz)
#define VA_ARENA_FREE(p)		free(p)
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"

#define VA_STR_MALLOC(sz)	  oom_malloc(sz)
#define VA_STR_REALLOC(p, sz) oom_realloc(p, sz)
#define VA_STR_FREE(p)		  free(p)
#define VA_STR_IMPLEMENTATION
#include "va_string.h"

#define VA_MAP_ARENA
#define VA_MAP_MALLOC(sz) oom_malloc(sz)
#define VA_MAP_FREE(p)	  free(p)
#define VA_MAP_IMPLEMENTATION
#include "va_map.h"

#define VA_BITS_ARENA
#define VA_BITS_MALLOC(sz)	   oom_malloc(sz)
#define VA_BITS_REALLOC(p, sz) oom_realloc(p, sz)
#define VA_BITS_FREE(p)		   free(p)
#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"

#define VA_VEC_ARENA
#define VA_VEC_MALLOC(sz)	  oom_malloc(sz)
#define VA_VEC_REALLOC(p, sz) oom_realloc(p, sz)
#define VA_VEC_FREE(p)		  free(p)
#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"

/* An operation runs a whole scenario and cleans up after itself. It returns true when everything
 * it did succeeded; a failed run must leave nothing for the caller to free. */
typedef bool (*oom_op_t)(void);

static void
sweep(oom_op_t op)
{
	enum
	{
		MAX_ALLOCATIONS = 1000
	};
	long injected = 0;
	for (long k = 0; k < MAX_ALLOCATIONS; k++)
	{
		oom_failures = 0;
		oom_countdown = k;
		bool ok = op();
		oom_countdown = -1;
		if (oom_failures == 0)
		{
			assert_true(ok); /* nothing failed, so the scenario must have worked */
			assert_true(injected > 0);
			return;
		}
		injected += oom_failures;
	}
	fail_msg("operation still allocating after %d allocations", MAX_ALLOCATIONS);
}

/* The builder invariants every failure must preserve. */
static bool
builder_sane(const va_str_builder_t *b)
{
	if (!b->data)
	{
		return b->len == 0 && b->cap == 0;
	}
	return b->len < b->cap && b->data[b->len] == '\0';
}

/* ---- arena ---- */

static bool
op_arena_create(void)
{
	va_arena_t *a = va_arena_create(64);
	if (!a)
	{
		return false;
	}
	va_arena_destroy(&a);
	return true;
}

static bool
op_arena_expand(void)
{
	va_arena_t *a = va_arena_create(32);
	if (!a)
	{
		return false;
	}
	char *p = (char *)va_arena_alloc(a, 16);
	memset(p, 'x', 16);
	bool ok = va_arena_expand(a, 4096) != NULL;
	if (!ok)
	{
		assert_int_equal(va_arena_total_size(a), 32); /* untouched, so p is still valid */
		assert_int_equal(p[15], 'x');
	}
	assert_non_null(va_arena_alloc(a, 8));
	va_arena_destroy(&a);
	return ok;
}

static bool
op_arena_realloc_growth(void)
{
	va_arena_t *a = va_arena_create(16);
	if (!a)
	{
		return false;
	}
	bool ok = va_arena_expand(a, 64) != NULL && va_arena_expand(a, 256) != NULL && va_arena_expand(a, 1024) != NULL;
	va_arena_destroy(&a);
	return ok;
}

/* ---- string builder ---- */

static bool
op_builder_from(void)
{
	va_str_builder_t b = va_str_builder_from(VA_STR_LIT("hello, world"));
	assert_true(builder_sane(&b));
	bool ok = b.data && strcmp(b.data, "hello, world") == 0;
	va_str_builder_free(&b);
	return ok;
}

static bool
op_dup(void)
{
	char *p = va_str_dup(VA_STR_LIT("duplicate me"));
	if (!p)
	{
		return false;
	}
	bool ok = strcmp(p, "duplicate me") == 0;
	free(p);
	return ok;
}

static bool
op_append_growth(void)
{
	va_str_builder_t b = va_str_builder();
	bool ok = true;
	for (int i = 0; i < 40 && ok; i++)
	{
		ok = va_str_append_cstr(&b, "0123456789");
		assert_true(builder_sane(&b));
	}
	if (ok)
	{
		assert_int_equal(b.len, 400);
	}
	va_str_builder_free(&b);
	return ok;
}

static bool
op_append_char_repeat(void)
{
	va_str_builder_t b = va_str_builder();
	bool ok = va_str_append_char(&b, 'a') && va_str_append_repeat(&b, '-', 100) && va_str_append_char(&b, 'z');
	assert_true(builder_sane(&b));
	va_str_builder_free(&b);
	return ok;
}

static bool
op_appendf(void)
{
	va_str_builder_t b = va_str_builder();
	bool ok = va_str_appendf(&b, "%d-%s-%0100d", 42, "text", 7) && va_str_appendf(&b, "%s", "tail");
	assert_true(builder_sane(&b));
	va_str_builder_free(&b);
	return ok;
}

static bool
op_join(void)
{
	const va_str_t parts[] = {VA_STR_LIT("alpha"), VA_STR_LIT("beta"), VA_STR_LIT("gamma"), VA_STR_LIT("delta"),
							  VA_STR_LIT("epsilon")};
	va_str_builder_t b = va_str_builder();
	bool ok = va_str_join(&b, parts, sizeof(parts) / sizeof(parts[0]), VA_STR_LIT(", "));
	assert_true(builder_sane(&b));
	va_str_builder_free(&b);
	return ok;
}

static bool
op_replace_all(void)
{
	va_str_builder_t b = va_str_builder_cap(8);
	bool ok = va_str_append(&b, VA_STR_LIT("a,b,c,d,e,f,g,h,i,j,k,l"));
	if (ok)
	{
		ok = va_str_replace_all(&b, VA_STR_LIT(","), VA_STR_LIT(" and then "));
		assert_true(builder_sane(&b));
		if (ok)
		{
			assert_true(va_str_starts_with(va_str_view(&b), VA_STR_LIT("a and then b")));
		}
		else
		{
			assert_true(va_str_eq(va_str_view(&b), VA_STR_LIT("a,b,c,d,e,f,g,h,i,j,k,l"))); /* unchanged on failure */
		}
	}
	va_str_builder_free(&b);
	return ok;
}

static bool
op_pad_right(void)
{
	va_str_builder_t b = va_str_builder();
	bool ok = va_str_append_cstr(&b, "ab") && va_str_pad_right(&b, 300, '.');
	assert_true(builder_sane(&b));
	va_str_builder_free(&b);
	return ok;
}

static bool
op_hex(void)
{
	static const unsigned char bytes[] = {0x00, 0x01, 0xde, 0xad, 0xbe, 0xef, 0x10, 0x20, 0x30, 0x40, 0x50, 0x60};
	va_str_builder_t hex = va_str_builder();
	bool ok = va_str_append_hex(&hex, bytes, sizeof(bytes));
	assert_true(builder_sane(&hex));
	if (ok)
	{
		va_str_builder_t back = va_str_builder();
		ok = va_str_append_hex_decoded(&back, va_str_view(&hex));
		assert_true(builder_sane(&back));
		if (ok)
		{
			assert_int_equal(back.len, sizeof(bytes));
			assert_memory_equal(back.data, bytes, sizeof(bytes));
		}
		va_str_builder_free(&back);
	}
	va_str_builder_free(&hex);
	return ok;
}

static bool
op_json_escaped(void)
{
	va_str_builder_t b = va_str_builder();
	bool ok = va_str_append_json_escaped(
		&b, VA_STR_LIT("quote \" slash \\ tab \t newline \n bell \x07 and a long tail........"));
	assert_true(builder_sane(&b));
	va_str_builder_free(&b);
	return ok;
}

static bool
op_unescaped(void)
{
	va_str_builder_t b = va_str_builder();
	bool ok =
		va_str_append_unescaped(&b, VA_STR_LIT("line one\\nline two\\t\\x41\\\"quoted\\\" and some more text to grow"));
	assert_true(builder_sane(&b));
	va_str_builder_free(&b);
	return ok;
}

/* ---- arena-backed builder ---- */

static bool
op_arena_builder(void)
{
	va_arena_t *a = va_arena_create(256);
	if (!a)
	{
		return false;
	}
	va_str_builder_t b = va_str_builder_arena(a, 8);
	bool ok = true;
	for (int i = 0; i < 20 && ok; i++)
	{
		ok = va_str_append_cstr(&b, "0123456789");
		assert_true(builder_sane(&b));
	}
	va_arena_destroy(&a);
	return ok;
}

static bool
op_arena_builder_replace_all(void)
{
	va_arena_t *a = va_arena_create(4096);
	if (!a)
	{
		return false;
	}
	va_str_builder_t b = va_str_builder_arena(a, 8);
	bool ok =
		va_str_append(&b, VA_STR_LIT("a,b,c,d,e,f,g,h")) && va_str_replace_all(&b, VA_STR_LIT(","), VA_STR_LIT(" - "));
	assert_true(builder_sane(&b));
	va_arena_destroy(&a);
	return ok;
}

/* ---- map ---- */

/* Every key 0..count-1 is present with its own value, and nothing else is. */
static bool
map_sane(va_map_t *m, uint32_t count)
{
	if (m->len != count)
	{
		return false;
	}
	for (uint32_t k = 0; k < count; k++)
	{
		int *v = (int *)va_map_get(m, &k);
		if (v == NULL || *v != (int)k * 3)
		{
			return false;
		}
	}
	uint32_t absent = count;
	return va_map_get(m, &absent) == NULL;
}

static bool
op_map_put(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	bool ok = true;
	for (uint32_t k = 0; k < 60 && ok; k++)
	{
		int v = (int)k * 3;
		ok = va_map_put(&m, &k, &v);
		assert_true(map_sane(&m, ok ? k + 1 : k));
	}
	va_map_free(&m);
	return ok;
}

static bool
op_map_reserve(void)
{
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	bool ok = va_map_reserve(&m, 5) && va_map_reserve(&m, 100);
	assert_true(map_sane(&m, 0));
	va_map_free(&m);
	return ok;
}

static bool
op_map_arena(void)
{
	va_arena_t *a = va_arena_create(64 * 1024);
	if (!a)
	{
		return false;
	}
	va_map_t m;
	va_map_init(&m, sizeof(uint32_t), sizeof(int), NULL, NULL);
	va_map_use_arena(&m, a);
	bool ok = true;
	for (uint32_t k = 0; k < 60 && ok; k++)
	{
		int v = (int)k * 3;
		ok = va_map_put(&m, &k, &v);
		assert_true(map_sane(&m, ok ? k + 1 : k));
	}
	va_arena_destroy(&a);
	return ok;
}

/* ---- bits ---- */

static bool
op_bits_resize(void)
{
	va_bits_set_t s;
	va_bits_set_init(&s);
	size_t expect = 0;
	bool ok = true;
	for (size_t n = 100; n <= 1000 && ok; n += 300)
	{
		ok = va_bits_set_resize(&s, n);
		/* a failure leaves the set as it was: same size, the marked bit still there */
		if (ok)
		{
			expect = n;
			va_bits_set_put(&s, 7);
		}
		assert_true(s.nbits == expect);
		assert_true(va_bits_set_count(&s) == (expect > 0 ? 1u : 0u));
	}
	va_bits_set_free(&s);
	return ok;
}

static bool
op_bits_arena(void)
{
	va_arena_t *a = va_arena_create(64 * 1024);
	if (!a)
	{
		return false;
	}
	va_bits_set_t s;
	va_bits_set_init(&s);
	va_bits_set_use_arena(&s, a);
	bool ok = va_bits_set_resize(&s, 100) && va_bits_set_resize(&s, 5000);
	assert_true(va_bits_set_count(&s) == 0);
	va_arena_destroy(&a);
	return ok;
}

/* ---- vec ---- */

typedef VA_VEC_T(int) int_vec_t;

/* The vector invariants every failure must preserve: nothing lost, nothing half-grown. */
static bool
vec_sane(const int_vec_t *v, size_t expected_len)
{
	if (v->data == NULL)
	{
		return v->len == 0 && v->cap == 0 && expected_len == 0;
	}
	if (v->len != expected_len || v->len > v->cap)
	{
		return false;
	}
	for (size_t i = 0; i < v->len; i++)
	{
		if (v->data[i] != (int)i)
		{
			return false;
		}
	}
	return true;
}

static bool
op_vec_push(void)
{
	int_vec_t v = VA_VEC_INIT;
	bool ok = true;
	for (int i = 0; i < 40 && ok; i++)
	{
		ok = VA_VEC_PUSH(&v, i);
		assert_true(vec_sane(&v, ok ? (size_t)i + 1 : (size_t)i));
	}
	VA_VEC_DESTROY(&v);
	return ok;
}

static bool
op_vec_reserve_resize(void)
{
	int_vec_t v = VA_VEC_INIT;
	bool ok = VA_VEC_RESERVE(&v, 10);
	if (ok)
	{
		ok = VA_VEC_RESIZE(&v, 30);
	}
	if (!ok)
	{
		assert_true(v.len <= v.cap);
	}
	VA_VEC_DESTROY(&v);
	return ok;
}

static bool
op_vec_insert(void)
{
	int_vec_t v = VA_VEC_INIT;
	bool ok = true;
	for (int i = 0; i < 20 && ok; i++)
	{
		ok = VA_VEC_INSERT(&v, v.len, i);
		assert_true(vec_sane(&v, ok ? (size_t)i + 1 : (size_t)i));
	}
	VA_VEC_DESTROY(&v);
	return ok;
}

static bool
op_vec_arena(void)
{
	va_arena_t *a = va_arena_create(1024);
	if (!a)
	{
		return false;
	}
	int_vec_t v = VA_VEC_INIT;
	VA_VEC_USE_ARENA(&v, a);
	bool ok = true;
	for (int i = 0; i < 40 && ok; i++)
	{
		ok = VA_VEC_PUSH(&v, i);
		assert_true(vec_sane(&v, ok ? (size_t)i + 1 : (size_t)i));
	}
	va_arena_destroy(&a);
	return ok;
}

#define SWEEP_TEST(name)                                                                                               \
	static void test_oom_##name(void **state)                                                                          \
	{                                                                                                                  \
		(void)state;                                                                                                   \
		sweep(op_##name);                                                                                              \
	}

SWEEP_TEST(arena_create)
SWEEP_TEST(arena_expand)
SWEEP_TEST(arena_realloc_growth)
SWEEP_TEST(builder_from)
SWEEP_TEST(dup)
SWEEP_TEST(append_growth)
SWEEP_TEST(append_char_repeat)
SWEEP_TEST(appendf)
SWEEP_TEST(join)
SWEEP_TEST(replace_all)
SWEEP_TEST(pad_right)
SWEEP_TEST(hex)
SWEEP_TEST(json_escaped)
SWEEP_TEST(unescaped)
SWEEP_TEST(arena_builder)
SWEEP_TEST(arena_builder_replace_all)
SWEEP_TEST(map_put)
SWEEP_TEST(map_reserve)
SWEEP_TEST(map_arena)
SWEEP_TEST(vec_push)
SWEEP_TEST(vec_reserve_resize)
SWEEP_TEST(vec_insert)
SWEEP_TEST(vec_arena)
SWEEP_TEST(bits_resize)
SWEEP_TEST(bits_arena)

/* ---- a full arena is the other way an arena-backed builder fails: no allocator involved ---- */

static void
test_arena_builder_full_arena(void **state)
{
	(void)state;
	va_arena_t *a = va_arena_create(64);
	assert_non_null(a);
	va_str_builder_t b = va_str_builder_arena(a, 8);
	assert_false(va_str_append_repeat(&b, 'x', 500));
	assert_true(builder_sane(&b));
	(void)va_str_append_cstr(&b, "ok"); /* usable or cleanly refusing, never corrupt */
	assert_true(builder_sane(&b));
	va_arena_destroy(&a);
}

static void
test_arena_builder_full_arena_replace_all(void **state)
{
	(void)state;
	va_arena_t *a = va_arena_create(96);
	assert_non_null(a);
	va_str_builder_t b = va_str_builder_arena(a, 8);
	assert_true(va_str_append(&b, VA_STR_LIT("a,b,c,d,e,f,g,h,i,j")));
	assert_false(va_str_replace_all(&b, VA_STR_LIT(","), VA_STR_LIT("..........")));
	assert_true(builder_sane(&b));
	assert_true(va_str_eq(va_str_view(&b), VA_STR_LIT("a,b,c,d,e,f,g,h,i,j")));
	va_arena_destroy(&a);
}

static void
test_huge_requests_fail_cleanly(void **state)
{
	(void)state;
	assert_null(va_arena_create(OOM_HUGE + 1));

	va_str_builder_t b = va_str_builder();
	assert_false(va_str_reserve(&b, SIZE_MAX / 2 + 10)); /* the doubling loop caps at the needed size */
	assert_true(builder_sane(&b));
	assert_false(va_str_reserve(&b, OOM_HUGE + 1));
	assert_true(builder_sane(&b));
	assert_true(va_str_append_cstr(&b, "still works"));
	va_str_builder_free(&b);

	assert_false(va_str_append_repeat(&b, 'x', OOM_HUGE + 1));
	/* len * 2 overflows size_t: rejected before the data is touched. */
	assert_false(va_str_append_hex(&b, "ab", SIZE_MAX / 2 + 1));
	assert_null(va_str_dup((va_str_t){"x", OOM_HUGE + 1}));

	va_bits_set_t bits;
	va_bits_set_init(&bits);
	assert_true(va_bits_set_resize(&bits, 64));
	assert_false(va_bits_set_resize(&bits, (size_t)1 << 40)); /* far more than the allocator will give */
	assert_true(bits.nbits == 64 && va_bits_set_count(&bits) == 0);
	va_bits_set_free(&bits);
}

int
main(void)
{
	const struct CMUnitTest tests[] = {
		cmocka_unit_test(test_oom_arena_create),
		cmocka_unit_test(test_oom_arena_expand),
		cmocka_unit_test(test_oom_arena_realloc_growth),
		cmocka_unit_test(test_oom_builder_from),
		cmocka_unit_test(test_oom_dup),
		cmocka_unit_test(test_oom_append_growth),
		cmocka_unit_test(test_oom_append_char_repeat),
		cmocka_unit_test(test_oom_appendf),
		cmocka_unit_test(test_oom_join),
		cmocka_unit_test(test_oom_replace_all),
		cmocka_unit_test(test_oom_pad_right),
		cmocka_unit_test(test_oom_hex),
		cmocka_unit_test(test_oom_json_escaped),
		cmocka_unit_test(test_oom_unescaped),
		cmocka_unit_test(test_oom_arena_builder),
		cmocka_unit_test(test_oom_arena_builder_replace_all),
		cmocka_unit_test(test_oom_map_put),
		cmocka_unit_test(test_oom_map_reserve),
		cmocka_unit_test(test_oom_map_arena),
		cmocka_unit_test(test_oom_vec_push),
		cmocka_unit_test(test_oom_vec_reserve_resize),
		cmocka_unit_test(test_oom_vec_insert),
		cmocka_unit_test(test_oom_vec_arena),
		cmocka_unit_test(test_oom_bits_resize),
		cmocka_unit_test(test_oom_bits_arena),
		cmocka_unit_test(test_huge_requests_fail_cleanly),
		cmocka_unit_test(test_arena_builder_full_arena),
		cmocka_unit_test(test_arena_builder_full_arena_replace_all),
	};
	return cmocka_run_group_tests(tests, NULL, NULL);
}
