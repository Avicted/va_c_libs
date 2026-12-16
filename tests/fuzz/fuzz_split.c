// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Splitting, tokenising, cutting and trimming: pieces stay inside the input and account for all of
 * it. The first bytes of the input pick the separators; the rest is the text. */
#include "fuzz.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	if (size < 3)
	{
		return 0;
	}
	const char sep_char = (char)data[0];
	const va_str_t sep_str = {(const char *)data + 1, data[1] % 3}; /* 0..2 bytes */
	const va_str_t in = {(const char *)data + 3, size - 3};
	va_str_t piece;

	/* split by one character: tokens + separators add up to the input */
	va_str_t rest = in;
	size_t total = 0;
	size_t count = 0;
	while (va_str_split_next(&rest, sep_char, &piece))
	{
		CHECK(within(piece, in));
		total += piece.len;
		count++;
		CHECK(count <= in.len + 1);
	}
	CHECK(count >= 1 && total + (count - 1) == in.len);
	CHECK(va_str_count(in, (va_str_t){&sep_char, 1}) == count - 1);

	/* split by a string */
	rest = in;
	total = 0;
	count = 0;
	while (va_str_split_next_str(&rest, sep_str, &piece))
	{
		CHECK(within(piece, in));
		total += piece.len;
		count++;
		CHECK(count <= in.len + 1);
	}
	if (sep_str.len == 0)
	{
		CHECK(count == 0);
	}
	else
	{
		CHECK(count >= 1 && total + (count - 1) * sep_str.len == in.len);
	}

	/* tokens: never empty, never containing a separator */
	rest = in;
	count = 0;
	while (va_str_next_token(&rest, sep_str, &piece))
	{
		CHECK(within(piece, in) && piece.len > 0);
		for (size_t i = 0; i < piece.len; i++)
		{
			CHECK(va_str_index_of_char(sep_str, piece.data[i]) < 0);
		}
		CHECK(++count <= in.len);
	}

	/* cut at the first separator */
	va_str_t before;
	va_str_t after;
	if (va_str_cut(in, sep_str, &before, &after) && sep_str.len > 0)
	{
		CHECK(within(before, in) && within(after, in));
		CHECK(before.len + sep_str.len + after.len == in.len);
		CHECK(before.len == (size_t)va_str_index_of(in, sep_str));
	}

	/* fixed-size split never overflows its output */
	va_str_t out[8];
	CHECK(va_str_split(in, sep_char, out, 8) <= 8);

	/* search results agree with each other */
	long first = va_str_index_of(in, sep_str);
	long last = va_str_last_index_of(in, sep_str);
	CHECK((first < 0) == (last < 0) && first <= last);
	CHECK(va_str_contains(in, sep_str) == (first >= 0));
	if (first >= 0)
	{
		CHECK(memcmp(in.data + first, sep_str.data, sep_str.len) == 0);
	}

	/* trimming and slicing only ever narrow the view */
	CHECK(within(va_str_trim(in), in) && within(va_str_trim_left(in), in) && within(va_str_trim_right(in), in));
	CHECK(within(va_str_trim_chars(in, sep_str), in));
	CHECK(within(va_str_substr(in, data[0], data[1]), in));
	CHECK(within(va_str_slice(in, data[1], data[0]), in));
	CHECK(within(va_str_strip_prefix(in, sep_str), in) && within(va_str_strip_suffix(in, sep_str), in));
	return 0;
}
