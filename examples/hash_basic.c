// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <inttypes.h>
#include <stdio.h>
#include <string.h>

#define VA_HASH_IMPLEMENTATION
#include "va_hash.h"

typedef struct
{
	int32_t x;
	int32_t y;
	const char *name;
} entry_t;

// Hash a struct field by field (never its padding bytes) with va_hash_combine.
static uint64_t
key_hash(const entry_t *k)
{
	uint64_t h = va_hash_u64((uint64_t)(uint32_t)k->x);
	h = va_hash_combine(h, (uint64_t)(uint32_t)k->y);
	return va_hash_combine(h, va_hash_bytes(k->name, strlen(k->name), 0));
}

int
main(void)
{
	const char *word = "arena";
	printf("fnv1a32(%s) = 0x%08" PRIx32 "\n", word, va_hash_fnv1a32(word, strlen(word)));
	printf("fnv1a64(%s) = 0x%016" PRIx64 "\n", word, va_hash_fnv1a64(word, strlen(word)));
	printf("bytes(%s, seed 1) = 0x%016" PRIx64 "\n", word, va_hash_bytes(word, strlen(word), 1));

	entry_t a = {1, 2, "door"};
	entry_t b = {2, 1, "door"};
	printf("key a = 0x%016" PRIx64 "\nkey b = 0x%016" PRIx64 "\n", key_hash(&a), key_hash(&b));
	return key_hash(&a) == key_hash(&b);
}
