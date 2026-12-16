// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Hex, JSON and C-escape coding on arbitrary bytes. */
#include "fuzz.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	va_str_t s = {(const char *)data, size};

	/* hex text -> bytes: every byte needs at least two characters of the input */
	va_str_builder_t decoded = va_str_builder();
	if (va_str_append_hex_decoded(&decoded, s))
	{
		CHECK(decoded.len <= size / 2);
	}
	va_str_builder_free(&decoded);

	/* bytes -> hex -> bytes is the identity */
	va_str_builder_t hex = va_str_builder();
	va_str_builder_t back = va_str_builder();
	CHECK(va_str_append_hex(&hex, data, size));
	CHECK(hex.len == size * 2);
	CHECK(va_str_append_hex_decoded(&back, va_str_view(&hex)));
	CHECK(back.len == size && (size == 0 || memcmp(back.data, data, size) == 0));
	va_str_builder_free(&hex);
	va_str_builder_free(&back);

	/* C escapes never produce more bytes than they read */
	va_str_builder_t unescaped = va_str_builder();
	if (va_str_append_unescaped(&unescaped, s))
	{
		CHECK(unescaped.len <= size);
	}
	va_str_builder_free(&unescaped);

	/* JSON escaping: no raw quote or control character survives, and nothing is lost */
	va_str_builder_t json = va_str_builder();
	CHECK(va_str_append_json_escaped(&json, s));
	CHECK(json.len >= size);
	for (size_t i = 0; i < json.len; i++)
	{
		unsigned char c = (unsigned char)json.data[i];
		if (c == '\\')
		{
			CHECK(i + 1 < json.len);
			i++; /* the escaped character */
			continue;
		}
		CHECK(c != '"' && c >= 0x20);
	}
	va_str_builder_free(&json);
	return 0;
}
