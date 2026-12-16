// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* Number parsing on arbitrary bytes: never crashes, and what parses round-trips. */
#include "fuzz.h"

int
LLVMFuzzerTestOneInput(const uint8_t *data, size_t size)
{
	va_str_t s = {(const char *)data, size};
	long l = 0;
	int32_t i32 = 0;
	float f = 0;
	double d = 0;
	bool b = false;

	bool is_long = va_str_parse_int(s, &l);
	if (is_long)
	{
		va_str_builder_t text = va_str_builder();
		long again = 0;
		CHECK(va_str_appendf(&text, "%ld", l));
		CHECK(va_str_parse_int(va_str_view(&text), &again) && again == l);
		va_str_builder_free(&text);
	}
	if (va_str_parse_i32(s, &i32))
	{
		CHECK(is_long && l == i32);
	}

	int base = size ? data[0] % 40 : 0; /* 0 (C prefixes), 2..36, and invalid bases */
	if (va_str_parse_long(s, base, &l))
	{
		CHECK(base == 0 || (base >= 2 && base <= 36));
	}

	(void)va_str_parse_float(s, &f);
	if (va_str_parse_double(s, &d) && d - d == 0) /* finite: it prints with %.17g and parses back unchanged */
	{
		va_str_builder_t text = va_str_builder();
		double again = 0;
		CHECK(va_str_appendf(&text, "%.17g", d));
		CHECK(va_str_parse_double(va_str_view(&text), &again) && again == d);
		va_str_builder_free(&text);
	}
	(void)va_str_parse_bool(s, &b);
	return 0;
}
