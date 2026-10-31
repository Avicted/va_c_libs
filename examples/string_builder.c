// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

/* va_builder_t: a growable, always NUL-terminated, heap-backed string. Mutating calls return false
 * when allocation fails, so check them; va_builder_free releases the buffer. */
#include <stdio.h>

#define VA_STRING_IMPLEMENTATION
#include "va_string.h"

static bool
build_report(va_builder_t *out)
{
	static const char *const names[] = {"arena", "string", "checker"};
	static const int lines[] = {821, 1436, 640};

	/* A fixed-width table: va_pad_right pads the whole builder, so build each row in its own. */
	for (size_t i = 0; i < sizeof names / sizeof names[0]; i++)
	{
		va_builder_t row = va_builder();
		bool ok =
			va_append_cstr(&row, names[i]) && va_pad_right(&row, 10, '.') && va_appendf(&row, "%5d lines", lines[i]);
		ok = ok && va_append(out, va_view(&row)) && va_append_char(out, '\n');
		va_builder_free(&row);
		if (!ok)
		{
			return false;
		}
	}
	return true;
}

int
main(void)
{
	va_builder_t report = va_builder_cap(128);
	if (!build_report(&report))
	{
		fprintf(stderr, "out of memory\n");
		va_builder_free(&report);
		return 1;
	}
	printf("%s\n", va_cstr(&report));

	/* join, replace, transform */
	va_str_t parts[] = {VA_LIT("gcc"), VA_LIT("clang"), VA_LIT("tcc")};
	va_builder_t list = va_builder();
	if (!va_join(&list, parts, 3, VA_LIT(", ")) || !va_replace_all(&list, VA_LIT("tcc"), VA_LIT("msvc")))
	{
		fprintf(stderr, "out of memory\n");
		va_builder_free(&list);
		va_builder_free(&report);
		return 1;
	}
	va_to_upper(&list);
	printf("compilers: %s (%zu bytes)\n", va_cstr(&list), list.len);

	/* encoders: JSON string body and lowercase hex */
	va_builder_t json = va_builder();
	const unsigned char bytes[] = {0xDE, 0xAD, 0xBE, 0xEF};
	bool ok = va_append_cstr(&json, "{\"quote\":\"") && va_append_json_escaped(&json, VA_LIT("say \"hi\"\n\tbye")) &&
			  va_append_cstr(&json, "\",\"id\":\"") && va_append_hex(&json, bytes, sizeof bytes) &&
			  va_append_cstr(&json, "\"}");
	if (ok)
	{
		printf("json: %s\n", va_cstr(&json));
	}

	/* and back: decode hex text ("de ad:0xBE,ef") into raw bytes */
	va_builder_t decoded = va_builder();
	if (va_append_hex_decoded(&decoded, VA_LIT("de ad:0xBE,ef")))
	{
		printf("decoded %zu bytes, first 0x%02x\n", decoded.len, (unsigned)(unsigned char)decoded.data[0]);
	}
	else
	{
		ok = false;
	}

	va_builder_free(&decoded);
	va_builder_free(&json);
	va_builder_free(&list);
	va_builder_free(&report);
	return ok ? 0 : 1;
}
