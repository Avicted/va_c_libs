// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

//    va_string.h - stb-style C99 string toolkit
//
//    Version: 0.2.2
//
//
//    Usage:
//    In exactly ONE translation unit, define VA_STRING_IMPLEMENTATION before
//    including this header:
//
//        #define VA_STRING_IMPLEMENTATION
//        #include "va_string.h"
//
//    All other translation units just #include "va_string.h".
//
//
//    Allocator override (override all three or none):
//
//        #define VA_STRING_MALLOC(sz)      my_alloc(sz)
//        #define VA_STRING_REALLOC(p, sz)  my_realloc(p, sz)
//        #define VA_STRING_FREE(p)         my_free(p)
//        #define VA_STRING_IMPLEMENTATION
//        #include "va_string.h"
//
//
//    va_str_t (view):
//    - Non-owning slice: pointer + length. NOT guaranteed NUL-terminated.
//    - All view operations are zero-allocation.
//    - Use VA_LIT("literal") for compile-time construction from string
//    literals.
//    - Use VA_FMT(v) with printf: printf("%.*s", VA_FMT(v))
//
//    va_builder_t (owning string):
//    - Growable, heap-allocated, always NUL-terminated.
//    - Mutating functions return bool; false means allocation failure.
//    - Free with va_builder_free().
//
//
//    Split iterators (va_split_next, va_split_next_str):
//    - Signal completion by setting rest->data = NULL after the last token.
//    - Initialize rest to a valid va_str_t (non-NULL data) before iterating.
//
//    Arena-backed builders (opt-in):
//    - Define VA_STRING_ARENA before including this header (and in the implementation
//      TU) and link va_arena.h's implementation. va_builder_arena() then creates a
//      builder whose storage lives in an arena_t: growth uses arena_realloc (in place
//      while the builder is the arena's most recent allocation), and va_builder_free
//      is a no-op -- the arena owns the memory. Do not interleave other allocations
//      with a growing arena builder if you want in-place growth.
//
//    Case operations (va_eq_ci, va_to_upper, va_to_lower) are ASCII-only.
//
//    Thread Safety:
//    - This library is NOT thread-safe. Callers must provide synchronization.

#ifndef VA_STRING_H
#define VA_STRING_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
#define VA_LIT(s) (va_str_t{(s), sizeof(s) - 1})
#else
#define VA_LIT(s) ((va_str_t){(s), sizeof(s) - 1})
#endif
#define VA_FMT(v) (int)(v).len, (v).data

#if defined(__MINGW32__)
#define VA_STRING_PRINTF(fmt, args) __attribute__((format(gnu_printf, fmt, args)))
#elif defined(__GNUC__) || defined(__clang__)
#define VA_STRING_PRINTF(fmt, args) __attribute__((format(printf, fmt, args)))
#else
#define VA_STRING_PRINTF(fmt, args)
#endif

#ifdef __cplusplus
extern "C"
{
#endif

	typedef struct va_str_s
	{
		const char *data;
		size_t len;
	} va_str_t;

	struct arena;

	typedef struct va_builder_s
	{
		char *data;
		size_t len;
		size_t cap;
		struct arena *arena; /* NULL: heap-backed. Set only by va_builder_arena. */
	} va_builder_t;

	/* --- View construction --- */

	va_str_t
	va_str(const char *cstr);

	va_str_t
	va_strn(const char *p, size_t n);

	va_str_t
	va_view(const va_builder_t *b);

	size_t
	va_copy_to(va_str_t s, char *out, size_t out_size);

	char *
	va_dup(va_str_t s);

	/* --- Comparison & search --- */

	bool
	va_eq(va_str_t a, va_str_t b);

	bool
	va_eq_ci(va_str_t a, va_str_t b);

	int
	va_cmp(va_str_t a, va_str_t b);

	bool
	va_starts_with(va_str_t s, va_str_t prefix);

	bool
	va_ends_with(va_str_t s, va_str_t suffix);

	bool
	va_contains(va_str_t s, va_str_t needle);

	long
	va_index_of(va_str_t s, va_str_t needle);

	long
	va_last_index_of(va_str_t s, va_str_t needle);

	long
	va_index_of_char(va_str_t s, char c);

	size_t
	va_count(va_str_t s, va_str_t needle);

	/* --- Trim / slice / strip --- */

	va_str_t
	va_trim(va_str_t s);

	va_str_t
	va_trim_left(va_str_t s);

	va_str_t
	va_trim_right(va_str_t s);

	va_str_t
	va_trim_chars(va_str_t s, va_str_t set);

	va_str_t
	va_substr(va_str_t s, size_t start, size_t len);

	va_str_t
	va_slice(va_str_t s, size_t start, size_t end);

	va_str_t
	va_strip_prefix(va_str_t s, va_str_t prefix);

	va_str_t
	va_strip_suffix(va_str_t s, va_str_t suffix);

	/* --- Split / tokenize --- */

	bool
	va_split_next(va_str_t *rest, char sep, va_str_t *out);

	bool
	va_split_next_str(va_str_t *rest, va_str_t sep, va_str_t *out);

	bool
	va_next_token(va_str_t *rest, va_str_t seps, va_str_t *out);

	bool
	va_cut(va_str_t s, va_str_t sep, va_str_t *before, va_str_t *after);

	size_t
	va_split(va_str_t s, char sep, va_str_t *out, size_t max);

	/* --- Parsing --- */

	bool
	va_parse_int(va_str_t s, long *out);

	bool
	va_parse_i32(va_str_t s, int32_t *out);

	/* Strict integer in the given base (0 = C prefixes: 0x.., 0..). Surrounding
	 * whitespace is allowed; anything else, or overflow, is false. */
	bool
	va_parse_long(va_str_t s, int base, long *out);

	bool
	va_parse_float(va_str_t s, float *out);

	bool
	va_parse_double(va_str_t s, double *out);

	bool
	va_parse_bool(va_str_t s, bool *out);

	/* --- Builder lifecycle --- */

	va_builder_t
	va_builder(void);

	va_builder_t
	va_builder_cap(size_t cap);

	va_builder_t
	va_builder_from(va_str_t s);

	void
	va_builder_free(va_builder_t *b);

	void
	va_builder_reset(va_builder_t *b);

#ifdef VA_STRING_ARENA
	/* Arena-backed builder; see "Arena-backed builders" above. cap is a hint. */
	va_builder_t
	va_builder_arena(struct arena *arena, size_t cap);
#endif

	bool
	va_reserve(va_builder_t *b, size_t additional);

	/* --- Builder append --- */

	bool
	va_append(va_builder_t *b, va_str_t s);

	bool
	va_append_cstr(va_builder_t *b, const char *s);

	bool
	va_append_char(va_builder_t *b, char c);

	bool
	va_append_repeat(va_builder_t *b, char c, size_t n);

	bool
	va_appendf(va_builder_t *b, const char *fmt, ...) VA_STRING_PRINTF(2, 3);

	bool
	va_join(va_builder_t *b, const va_str_t *parts, size_t count, va_str_t sep);

	/* Appends len bytes as lowercase hex, two digits per byte, no separators. */
	bool
	va_append_hex(va_builder_t *b, const void *data, size_t len);

	/* Appends s escaped for the inside of a JSON string (no surrounding quotes):
	 * " \ and control characters are escaped; bytes >= 0x80 pass through. */
	bool
	va_append_json_escaped(va_builder_t *b, va_str_t s);

	/* Appends s with C escapes decoded: \n \r \t \0 \\ \" \' \xHH.
	 * False on allocation failure or a malformed/unknown escape; b may then hold
	 * a partial result (reset it). */
	bool
	va_append_unescaped(va_builder_t *b, va_str_t s);

	/* Appends the bytes of hex text: digit pairs, either case, optionally separated by
	 * whitespace, ',' or ':', each optionally 0x-prefixed ("01 03 0x00", "de:ad:BE:EF").
	 * The inverse of va_append_hex. False on allocation failure, a non-hex character or an
	 * odd digit count (also a separator splitting a pair); b may then hold a partial result. */
	bool
	va_append_hex_decoded(va_builder_t *b, va_str_t s);

	/* --- Builder transform (ASCII) --- */

	void
	va_to_upper(va_builder_t *b);

	void
	va_to_lower(va_builder_t *b);

	void
	va_reverse(va_builder_t *b);

	bool
	va_replace_all(va_builder_t *b, va_str_t from, va_str_t to);

	bool
	va_pad_right(va_builder_t *b, size_t width, char fill);

	/* --- Builder access --- */

	const char *
	va_cstr(va_builder_t *b);

#ifdef __cplusplus
}
#endif

#endif // VA_STRING_H

// ================== IMPLEMENTATION ==================
#ifdef VA_STRING_IMPLEMENTATION
#ifndef VA_STRING_IMPLEMENTED
#define VA_STRING_IMPLEMENTED

#ifndef VA_STRING_MALLOC
#define VA_STRING_MALLOC(sz)	 malloc(sz)
#define VA_STRING_REALLOC(p, sz) realloc(p, sz)
#define VA_STRING_FREE(p)		 free(p)
#endif

#include <errno.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef VA_STRING_ARENA
#include "va_arena.h"
#endif

static bool
va__is_ws(char c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\f' || c == '\v';
}

static char
va__to_lower_c(char c)
{
	return (c >= 'A' && c <= 'Z') ? (char)(c + ('a' - 'A')) : c;
}

static char
va__to_upper_c(char c)
{
	return (c >= 'a' && c <= 'z') ? (char)(c - ('a' - 'A')) : c;
}

/* ---- view construction ---- */

va_str_t
va_str(const char *cstr)
{
	va_str_t s = {NULL, 0};
	if (cstr)
	{
		s.data = cstr;
		s.len = strlen(cstr);
	}
	return s;
}

va_str_t
va_strn(const char *p, size_t n)
{
	va_str_t s;
	s.data = p;
	s.len = n;
	return s;
}

va_str_t
va_view(const va_builder_t *b)
{
	va_str_t s = {NULL, 0};
	if (b && b->data)
	{
		s.data = b->data;
		s.len = b->len;
	}
	return s;
}

size_t
va_copy_to(va_str_t s, char *out, size_t out_size)
{
	if (!out || out_size == 0)
	{
		return 0;
	}
	size_t n = (s.len < out_size - 1) ? s.len : out_size - 1;
	if (n > 0 && s.data)
	{
		memcpy(out, s.data, n);
	}
	out[n] = '\0';
	return n;
}

char *
va_dup(va_str_t s)
{
	char *p = (char *)VA_STRING_MALLOC(s.len + 1);
	if (!p)
	{
		return NULL;
	}
	if (s.len > 0 && s.data)
	{
		memcpy(p, s.data, s.len);
	}
	p[s.len] = '\0';
	return p;
}

/* ---- comparison & search ---- */

bool
va_eq(va_str_t a, va_str_t b)
{
	if (a.len != b.len)
	{
		return false;
	}
	if (a.len == 0)
	{
		return true;
	}
	return memcmp(a.data, b.data, a.len) == 0;
}

bool
va_eq_ci(va_str_t a, va_str_t b)
{
	if (a.len != b.len)
	{
		return false;
	}
	for (size_t i = 0; i < a.len; i++)
	{
		if (va__to_lower_c(a.data[i]) != va__to_lower_c(b.data[i]))
		{
			return false;
		}
	}
	return true;
}

int
va_cmp(va_str_t a, va_str_t b)
{
	size_t min_len = a.len < b.len ? a.len : b.len;
	if (min_len > 0)
	{
		int r = memcmp(a.data, b.data, min_len);
		if (r != 0)
		{
			return r;
		}
	}
	if (a.len < b.len)
	{
		return -1;
	}
	if (a.len > b.len)
	{
		return 1;
	}
	return 0;
}

bool
va_starts_with(va_str_t s, va_str_t prefix)
{
	if (prefix.len > s.len)
	{
		return false;
	}
	if (prefix.len == 0)
	{
		return true;
	}
	return memcmp(s.data, prefix.data, prefix.len) == 0;
}

bool
va_ends_with(va_str_t s, va_str_t suffix)
{
	if (suffix.len > s.len)
	{
		return false;
	}
	if (suffix.len == 0)
	{
		return true;
	}
	return memcmp(s.data + s.len - suffix.len, suffix.data, suffix.len) == 0;
}

bool
va_contains(va_str_t s, va_str_t needle)
{
	return va_index_of(s, needle) >= 0;
}

long
va_index_of(va_str_t s, va_str_t needle)
{
	if (needle.len == 0)
	{
		return 0;
	}
	if (needle.len > s.len)
	{
		return -1;
	}
	size_t limit = s.len - needle.len;
	for (size_t i = 0; i <= limit; i++)
	{
		if (memcmp(s.data + i, needle.data, needle.len) == 0)
		{
			return (long)i;
		}
	}
	return -1;
}

long
va_last_index_of(va_str_t s, va_str_t needle)
{
	if (needle.len == 0)
	{
		return (long)s.len;
	}
	if (needle.len > s.len)
	{
		return -1;
	}
	size_t limit = s.len - needle.len;
	for (size_t i = limit + 1; i-- > 0;)
	{
		if (memcmp(s.data + i, needle.data, needle.len) == 0)
		{
			return (long)i;
		}
	}
	return -1;
}

long
va_index_of_char(va_str_t s, char c)
{
	for (size_t i = 0; i < s.len; i++)
	{
		if (s.data[i] == c)
		{
			return (long)i;
		}
	}
	return -1;
}

size_t
va_count(va_str_t s, va_str_t needle)
{
	if (needle.len == 0 || needle.len > s.len)
	{
		return 0;
	}
	size_t n = 0;
	size_t i = 0;
	size_t limit = s.len - needle.len;
	while (i <= limit)
	{
		if (memcmp(s.data + i, needle.data, needle.len) == 0)
		{
			n++;
			i += needle.len;
		}
		else
		{
			i++;
		}
	}
	return n;
}

/* ---- trim / slice / strip ---- */

va_str_t
va_trim_left(va_str_t s)
{
	while (s.len > 0 && va__is_ws(s.data[0]))
	{
		s.data++;
		s.len--;
	}
	return s;
}

va_str_t
va_trim_right(va_str_t s)
{
	while (s.len > 0 && va__is_ws(s.data[s.len - 1]))
	{
		s.len--;
	}
	return s;
}

va_str_t
va_trim(va_str_t s)
{
	return va_trim_right(va_trim_left(s));
}

va_str_t
va_trim_chars(va_str_t s, va_str_t set)
{
	while (s.len > 0 && va_index_of_char(set, s.data[0]) >= 0)
	{
		s.data++;
		s.len--;
	}
	while (s.len > 0 && va_index_of_char(set, s.data[s.len - 1]) >= 0)
	{
		s.len--;
	}
	return s;
}

va_str_t
va_substr(va_str_t s, size_t start, size_t len)
{
	if (start >= s.len)
	{
		va_str_t empty = {s.data ? s.data + s.len : NULL, 0};
		return empty;
	}
	size_t avail = s.len - start;
	if (len > avail)
	{
		len = avail;
	}
	va_str_t r;
	r.data = s.data + start;
	r.len = len;
	return r;
}

va_str_t
va_slice(va_str_t s, size_t start, size_t end)
{
	if (start > s.len)
	{
		start = s.len;
	}
	if (end > s.len)
	{
		end = s.len;
	}
	if (end < start)
	{
		end = start;
	}
	va_str_t r;
	r.data = s.data + start;
	r.len = end - start;
	return r;
}

va_str_t
va_strip_prefix(va_str_t s, va_str_t prefix)
{
	if (!va_starts_with(s, prefix))
	{
		return s;
	}
	va_str_t r;
	r.data = s.data + prefix.len;
	r.len = s.len - prefix.len;
	return r;
}

va_str_t
va_strip_suffix(va_str_t s, va_str_t suffix)
{
	if (!va_ends_with(s, suffix))
	{
		return s;
	}
	va_str_t r;
	r.data = s.data;
	r.len = s.len - suffix.len;
	return r;
}

/* ---- split / tokenize ---- */

bool
va_split_next(va_str_t *rest, char sep, va_str_t *out)
{
	if (!rest || !out || !rest->data)
	{
		return false;
	}
	long idx = va_index_of_char(*rest, sep);
	if (idx < 0)
	{
		*out = *rest;
		rest->data = NULL;
		rest->len = 0;
	}
	else
	{
		out->data = rest->data;
		out->len = (size_t)idx;
		rest->data = rest->data + idx + 1;
		rest->len = rest->len - (size_t)idx - 1;
	}
	return true;
}

bool
va_split_next_str(va_str_t *rest, va_str_t sep, va_str_t *out)
{
	if (!rest || !out || sep.len == 0 || !rest->data)
	{
		return false;
	}
	long idx = va_index_of(*rest, sep);
	if (idx < 0)
	{
		*out = *rest;
		rest->data = NULL;
		rest->len = 0;
	}
	else
	{
		out->data = rest->data;
		out->len = (size_t)idx;
		rest->data = rest->data + (size_t)idx + sep.len;
		rest->len = rest->len - (size_t)idx - sep.len;
	}
	return true;
}

bool
va_next_token(va_str_t *rest, va_str_t seps, va_str_t *out)
{
	if (!rest || !out)
	{
		return false;
	}
	while (rest->len > 0 && va_index_of_char(seps, rest->data[0]) >= 0)
	{
		rest->data++;
		rest->len--;
	}
	if (rest->len == 0)
	{
		return false;
	}
	size_t i = 0;
	while (i < rest->len && va_index_of_char(seps, rest->data[i]) < 0)
	{
		i++;
	}
	out->data = rest->data;
	out->len = i;
	rest->data += i;
	rest->len -= i;
	return true;
}

bool
va_cut(va_str_t s, va_str_t sep, va_str_t *before, va_str_t *after)
{
	long idx = va_index_of(s, sep);
	if (idx < 0)
	{
		if (before)
		{
			*before = s;
		}
		if (after)
		{
			after->data = s.data ? s.data + s.len : NULL;
			after->len = 0;
		}
		return false;
	}
	if (before)
	{
		before->data = s.data;
		before->len = (size_t)idx;
	}
	if (after)
	{
		after->data = s.data + (size_t)idx + sep.len;
		after->len = s.len - (size_t)idx - sep.len;
	}
	return true;
}

size_t
va_split(va_str_t s, char sep, va_str_t *out, size_t max)
{
	if (!out || max == 0)
	{
		return 0;
	}
	size_t n = 0;
	va_str_t rest = s;
	va_str_t tok;
	while (n < max && va_split_next(&rest, sep, &tok))
	{
		out[n++] = tok;
	}
	return n;
}

/* ---- parsing ---- */

bool
va_parse_int(va_str_t s, long *out)
{
	return va_parse_long(s, 10, out);
}

bool
va_parse_long(va_str_t s, int base, long *out)
{
	s = va_trim(s);
	if (s.len == 0 || s.len > 63)
	{
		return false;
	}
	char buf[64];
	memcpy(buf, s.data, s.len);
	buf[s.len] = '\0';

	char *end;
	errno = 0;
	long val = strtol(buf, &end, base);
	if (errno != 0 || end == buf || *end != '\0')
	{
		return false;
	}
	if (out)
	{
		*out = val;
	}
	return true;
}

bool
va_parse_i32(va_str_t s, int32_t *out)
{
	long val;
	if (!va_parse_int(s, &val))
	{
		return false;
	}
	if (val < INT32_MIN || val > INT32_MAX)
	{
		return false;
	}
	if (out)
	{
		*out = (int32_t)val;
	}
	return true;
}

bool
va_parse_double(va_str_t s, double *out)
{
	s = va_trim(s);
	if (s.len == 0 || s.len > 63)
	{
		return false;
	}
	/* strtod reads the decimal separator of the current locale (a comma under de_DE). The text is
	 * always C-locale ("1.5"): swap its '.' for the locale's separator, and refuse text that uses
	 * the locale's own separator. */
	const char *point = localeconv()->decimal_point;
	size_t point_len = point ? strlen(point) : 0;
	if (point_len == 0 || point_len > 8)
	{
		point = ".";
		point_len = 1;
	}
	char buf[64 + 8];
	size_t n = 0;
	bool swapped = false; /* only the first '.' is swapped; a second one still fails the parse */
	for (size_t i = 0; i < s.len; i++)
	{
		if (s.data[i] == '.' && !swapped)
		{
			memcpy(buf + n, point, point_len);
			n += point_len;
			swapped = true;
		}
		else if (point[0] != '.' && s.data[i] == point[0])
		{
			return false; /* valid text never holds a locale separator byte */
		}
		else
		{
			buf[n++] = s.data[i];
		}
	}
	buf[n] = '\0';

	char *end;
	errno = 0;
	double val = strtod(buf, &end);
	if (errno != 0 || end == buf || *end != '\0')
	{
		return false;
	}
	if (out)
	{
		*out = val;
	}
	return true;
}

bool
va_parse_float(va_str_t s, float *out)
{
	double val;
	if (!va_parse_double(s, &val))
	{
		return false;
	}
	if (out)
	{
		*out = (float)val;
	}
	return true;
}

bool
va_parse_bool(va_str_t s, bool *out)
{
	s = va_trim(s);
	bool val;
	if (va_eq_ci(s, VA_LIT("true")) || va_eq_ci(s, VA_LIT("yes")) || va_eq(s, VA_LIT("1")))
	{
		val = true;
	}
	else if (va_eq_ci(s, VA_LIT("false")) || va_eq_ci(s, VA_LIT("no")) || va_eq(s, VA_LIT("0")))
	{
		val = false;
	}
	else
	{
		return false;
	}
	if (out)
	{
		*out = val;
	}
	return true;
}

/* ---- builder ---- */

va_builder_t
va_builder(void)
{
	va_builder_t b = {NULL, 0, 0, NULL};
	return b;
}

va_builder_t
va_builder_cap(size_t cap)
{
	va_builder_t b = {NULL, 0, 0, NULL};
	if (cap > SIZE_MAX - 1)
	{
		return b;
	}
	size_t alloc = cap < 15 ? 16 : cap + 1;
	b.data = (char *)VA_STRING_MALLOC(alloc);
	if (b.data)
	{
		b.data[0] = '\0';
		b.cap = alloc;
	}
	return b;
}

#ifdef VA_STRING_ARENA
va_builder_t
va_builder_arena(struct arena *arena, size_t cap)
{
	va_builder_t b = {NULL, 0, 0, NULL};
	b.arena = arena;
	if (cap > 0)
	{
		va_reserve(&b, cap); /* on failure the builder stays empty; later appends retry */
	}
	return b;
}
#endif

va_builder_t
va_builder_from(va_str_t s)
{
	va_builder_t b = va_builder();
	if (s.len > 0)
	{
		va_append(&b, s);
	}
	return b;
}

void
va_builder_free(va_builder_t *b)
{
	if (b && b->data)
	{
		if (!b->arena) /* arena-backed storage belongs to the arena */
		{
			VA_STRING_FREE(b->data);
		}
		b->data = NULL;
		b->len = 0;
		b->cap = 0;
	}
}

void
va_builder_reset(va_builder_t *b)
{
	if (b && b->data)
	{
		b->len = 0;
		b->data[0] = '\0';
	}
}

bool
va_reserve(va_builder_t *b, size_t additional)
{
	if (!b)
	{
		return false;
	}
	if (additional > SIZE_MAX - b->len - 1)
	{
		return false;
	}
	size_t needed = b->len + additional + 1;
	if (needed <= b->cap)
	{
		return true;
	}
	size_t new_cap = b->cap ? b->cap : 16;
	while (new_cap < needed)
	{
		if (new_cap > SIZE_MAX / 2)
		{
			new_cap = needed;
			break;
		}
		new_cap *= 2;
	}
	char *p;
#ifdef VA_STRING_ARENA
	if (b->arena)
	{
		p = (char *)arena_realloc(b->arena, b->data, b->cap, new_cap);
	}
	else
#endif
	{
		p = (char *)VA_STRING_REALLOC(b->data, new_cap);
	}
	if (!p)
	{
		return false;
	}
	if (!b->data)
	{
		p[0] = '\0'; /* a fresh buffer is a valid empty string */
	}
	b->data = p;
	b->cap = new_cap;
	return true;
}

/* ---- builder append ---- */

bool
va_append(va_builder_t *b, va_str_t s)
{
	if (!b)
	{
		return false;
	}
	if (s.len == 0)
	{
		return true;
	}
	if (!s.data)
	{
		return false; /* malformed view: a length without bytes */
	}
	if (!va_reserve(b, s.len) || !b->data)
	{
		return false;
	}
	memcpy(b->data + b->len, s.data, s.len);
	b->len += s.len;
	b->data[b->len] = '\0';
	return true;
}

bool
va_append_cstr(va_builder_t *b, const char *s)
{
	if (!s)
	{
		return b != NULL;
	}
	return va_append(b, va_str(s));
}

bool
va_append_char(va_builder_t *b, char c)
{
	if (!b)
	{
		return false;
	}
	if (!va_reserve(b, 1))
	{
		return false;
	}
	b->data[b->len++] = c;
	b->data[b->len] = '\0';
	return true;
}

bool
va_append_repeat(va_builder_t *b, char c, size_t n)
{
	if (!b || n == 0)
	{
		return b != NULL;
	}
	if (!va_reserve(b, n))
	{
		return false;
	}
	memset(b->data + b->len, (unsigned char)c, n);
	b->len += n;
	b->data[b->len] = '\0';
	return true;
}

bool
va_appendf(va_builder_t *b, const char *fmt, ...)
{
	if (!b || !fmt)
	{
		return false;
	}
	va_list args;
	va_start(args, fmt);
	int needed = vsnprintf(NULL, 0, fmt, args);
	va_end(args);
	if (needed < 0)
	{
		return false;
	}
	if (!va_reserve(b, (size_t)needed))
	{
		return false;
	}
	va_start(args, fmt);
	vsnprintf(b->data + b->len, (size_t)needed + 1, fmt, args);
	va_end(args);
	b->len += (size_t)needed;
	return true;
}

bool
va_join(va_builder_t *b, const va_str_t *parts, size_t count, va_str_t sep)
{
	if (!b || !parts || count == 0)
	{
		return b != NULL;
	}
	for (size_t i = 0; i < count; i++)
	{
		if (!va_append(b, parts[i]))
		{
			return false;
		}
		if (i + 1 < count && sep.len > 0)
		{
			if (!va_append(b, sep))
			{
				return false;
			}
		}
	}
	return true;
}

bool
va_append_hex(va_builder_t *b, const void *data, size_t len)
{
	static const char digits[] = "0123456789abcdef";
	if (!b || (len > 0 && !data))
	{
		return false;
	}
	if (len > (SIZE_MAX - 1) / 2 || !va_reserve(b, len * 2))
	{
		return false;
	}
	const unsigned char *p = (const unsigned char *)data;
	for (size_t i = 0; i < len; i++)
	{
		b->data[b->len++] = digits[p[i] >> 4];
		b->data[b->len++] = digits[p[i] & 0x0F];
	}
	b->data[b->len] = '\0';
	return true;
}

bool
va_append_json_escaped(va_builder_t *b, va_str_t s)
{
	if (!b)
	{
		return false;
	}
	for (size_t i = 0; i < s.len; i++)
	{
		unsigned char c = (unsigned char)s.data[i];
		bool ok;
		switch (c)
		{
		case '"':
			ok = va_append_cstr(b, "\\\"");
			break;
		case '\\':
			ok = va_append_cstr(b, "\\\\");
			break;
		case '\n':
			ok = va_append_cstr(b, "\\n");
			break;
		case '\r':
			ok = va_append_cstr(b, "\\r");
			break;
		case '\t':
			ok = va_append_cstr(b, "\\t");
			break;
		case '\b':
			ok = va_append_cstr(b, "\\b");
			break;
		case '\f':
			ok = va_append_cstr(b, "\\f");
			break;
		default:
			ok = c < 0x20 ? va_appendf(b, "\\u%04x", (unsigned)c) : va_append_char(b, (char)c);
			break;
		}
		if (!ok)
		{
			return false;
		}
	}
	return true;
}

static int
va__hex_val(char c)
{
	if (c >= '0' && c <= '9')
	{
		return c - '0';
	}
	if (c >= 'a' && c <= 'f')
	{
		return c - 'a' + 10;
	}
	if (c >= 'A' && c <= 'F')
	{
		return c - 'A' + 10;
	}
	return -1;
}

bool
va_append_unescaped(va_builder_t *b, va_str_t s)
{
	if (!b)
	{
		return false;
	}
	for (size_t i = 0; i < s.len; i++)
	{
		char c = s.data[i];
		if (c != '\\')
		{
			if (!va_append_char(b, c))
			{
				return false;
			}
			continue;
		}
		if (++i >= s.len)
		{
			return false; /* dangling backslash */
		}
		switch (s.data[i])
		{
		case 'n':
			c = '\n';
			break;
		case 'r':
			c = '\r';
			break;
		case 't':
			c = '\t';
			break;
		case '0':
			c = '\0';
			break;
		case '\\':
		case '"':
		case '\'':
			c = s.data[i];
			break;
		case 'x':
		{
			int hi = i + 2 < s.len ? va__hex_val(s.data[i + 1]) : -1;
			int lo = hi < 0 ? -1 : va__hex_val(s.data[i + 2]);
			if (lo < 0)
			{
				return false;
			}
			c = (char)(hi << 4 | lo);
			i += 2;
			break;
		}
		default:
			return false;
		}
		if (!va_append_char(b, c))
		{
			return false;
		}
	}
	return true;
}

bool
va_append_hex_decoded(va_builder_t *b, va_str_t s)
{
	if (!b || (s.len > 0 && !s.data))
	{
		return false;
	}
	int hi = -1; /* first digit of the pair being read */
	for (size_t i = 0; i < s.len; i++)
	{
		char c = s.data[i];
		if (c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == ',' || c == ':')
		{
			if (hi >= 0)
			{
				return false; /* separator in the middle of a byte */
			}
			continue;
		}
		if (hi < 0 && c == '0' && i + 1 < s.len && (s.data[i + 1] == 'x' || s.data[i + 1] == 'X'))
		{
			if (i + 2 >= s.len || va__hex_val(s.data[i + 2]) < 0)
			{
				return false; /* prefix without digits */
			}
			i++;
			continue;
		}
		int v = va__hex_val(c);
		if (v < 0)
		{
			return false;
		}
		if (hi < 0)
		{
			hi = v;
			continue;
		}
		if (!va_append_char(b, (char)(hi << 4 | v)))
		{
			return false;
		}
		hi = -1;
	}
	return hi < 0;
}

/* ---- builder transform ---- */

void
va_to_upper(va_builder_t *b)
{
	if (!b || !b->data)
	{
		return;
	}
	for (size_t i = 0; i < b->len; i++)
	{
		b->data[i] = va__to_upper_c(b->data[i]);
	}
}

void
va_to_lower(va_builder_t *b)
{
	if (!b || !b->data)
	{
		return;
	}
	for (size_t i = 0; i < b->len; i++)
	{
		b->data[i] = va__to_lower_c(b->data[i]);
	}
}

void
va_reverse(va_builder_t *b)
{
	if (!b || b->len < 2)
	{
		return;
	}
	size_t lo = 0;
	size_t hi = b->len - 1;
	while (lo < hi)
	{
		char tmp = b->data[lo];
		b->data[lo] = b->data[hi];
		b->data[hi] = tmp;
		lo++;
		hi--;
	}
}

bool
va_replace_all(va_builder_t *b, va_str_t from, va_str_t to)
{
	if (!b || from.len == 0)
	{
		return false;
	}
	if (!b->data || b->len == 0)
	{
		return true; /* no buffer, or nothing in it: nothing to replace */
	}
	va_str_t src = {b->data, b->len};
	if (!va_contains(src, from))
	{
		return true;
	}
	va_builder_t result = va_builder();
	result.arena = b->arena;
	while (src.len > 0)
	{
		long idx = va_index_of(src, from);
		if (idx < 0)
		{
			if (!va_append(&result, src))
			{
				va_builder_free(&result);
				return false;
			}
			break;
		}
		va_str_t chunk = {src.data, (size_t)idx};
		if (!va_append(&result, chunk) || !va_append(&result, to))
		{
			va_builder_free(&result);
			return false;
		}
		src.data += (size_t)idx + from.len;
		src.len -= (size_t)idx + from.len;
	}
	va_builder_free(b);
	*b = result;
	return true;
}

bool
va_pad_right(va_builder_t *b, size_t width, char fill)
{
	if (!b || b->len >= width)
	{
		return true;
	}
	return va_append_repeat(b, fill, width - b->len);
}

/* ---- builder access ---- */

const char *
va_cstr(va_builder_t *b)
{
	if (!b || !b->data)
	{
		return (const char *)"";
	}
	return (const char *)b->data;
}

#endif // VA_STRING_IMPLEMENTED
#endif // VA_STRING_IMPLEMENTATION
