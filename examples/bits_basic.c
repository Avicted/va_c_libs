// SPDX-License-Identifier: MPL-2.0
// Copyright (c) 2026 Victor Anderssén
// This Source Code Form is subject to the terms of the Mozilla Public License, v. 2.0.
// If a copy of the MPL was not distributed with this file, You can obtain one at
// https://mozilla.org/MPL/2.0/.

#include <inttypes.h>
#include <stdio.h>

#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"

int
main(void)
{
	// Bit operations.
	const uint32_t x = 0x00F0u;
	printf("popcount(0x%" PRIX32 ") = %u, clz = %u, ctz = %u\n", x, va_bits_popcount32(x), va_bits_clz32(x),
		   va_bits_ctz32(x));
	printf("next_pow2(1000) = %" PRIu32 ", log2(1024) = %u\n", va_bits_next_pow2_32(1000), va_bits_log2_32(1024));
	printf("rotl32(0x80000001, 4) = 0x%08" PRIX32 "\n", va_bits_rotl32(0x80000001u, 4));

	// Byte order: write a little-endian header, read it back, whatever the host's endianness is.
	unsigned char header[8];
	va_bits_store_le16(header, 0xCAFE);
	va_bits_store_be32(header + 2, 0x01020304u);
	printf("header:");
	for (size_t i = 0; i < 6; i++)
	{
		printf(" %02X", header[i]);
	}
	printf("\nle16 = 0x%04X, be32 = 0x%08" PRIX32 "\n", va_bits_load_le16(header), va_bits_load_be32(header + 2));

	// Bit fields: pack a 3-bit kind, a 5-bit level and a 12-bit id into one word.
	uint64_t packed = 0;
	packed = va_bits_insert64(packed, 0, 3, 5);
	packed = va_bits_insert64(packed, 3, 5, 17);
	packed = va_bits_insert64(packed, 8, 12, 1234);
	printf("packed = 0x%" PRIX64 ": kind %" PRIu64 ", level %" PRIu64 ", id %" PRIu64 "\n", packed,
		   va_bits_extract64(packed, 0, 3), va_bits_extract64(packed, 3, 5), va_bits_extract64(packed, 8, 12));
	return !(va_bits_extract64(packed, 8, 12) == 1234 && va_bits_load_be32(header + 2) == 0x01020304u);
}
