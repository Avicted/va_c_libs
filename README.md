# va_c_libs

Small single-header C libraries in the style of stb. Copy a header into your project, define its
`_IMPLEMENTATION` macro in one `.c` file, and you are done. No build system, no dependencies beyond
the C library.

| Header | Provides |
|--------|----------|
| [`va_arena.h`](include/va_arena.h) | Arena allocator with temporary scopes and optional virtual-memory reservation |
| [`va_string.h`](include/va_string.h) | String views, growable string builders, splitting and parsing |
| [`va_vec.h`](include/va_vec.h) | Typed growable array |
| [`va_map.h`](include/va_map.h) | Open-addressing hash map |
| [`va_hash.h`](include/va_hash.h) | FNV-1a, a seeded 64-bit hash, integer mixers |
| [`va_bits.h`](include/va_bits.h) | Bit operations, byte order, bit fields, bitset |
| [`va_dsp.h`](include/va_dsp.h) | Audio sample basics: gain, conversion, biquad filters (needs `-lm`) |
| [`va_test.h`](include/va_test.h) | Unit-test harness |

All of them are C99 and also compile as C++11 and later. The string builders, vector, map and
bitset can keep their storage in a `va_arena.h` arena instead of the heap. Each header documents
its API, configuration macros and error handling at the top.

## Use

```c
#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"

typedef VA_VEC_T(int) int_vec_t;

int
main(void)
{
	int_vec_t v = VA_VEC_INIT;
	VA_VEC_PUSH(&v, 42);
	/* ... */
}
```

The [examples](examples/) show each library in a complete program, and
[docs/VENDORING.md](docs/VENDORING.md) explains how to copy the headers into a project.

## Platforms

| Target | Tested with |
|--------|-------------|
| Linux x86-64 | gcc and clang, C99 to C23, sanitizers, valgrind, fuzzing |
| 32-bit x86 | `make test-m32` |
| C++11, 17, 20 | `make test-cxx` |
| Windows | mingw-w64 under wine |
| Embedded without virtual memory | `VA_ARENA_NO_VM`, see `tests/embedded_smoke.c` |
| ARM Cortex-M4 | compiled and linked only |

## Building and testing

You need `make` and Docker; the toolchain lives in the dev image. `make` lists the targets,
`make test` runs the tests and `make check` runs everything. `NATIVE=1 make test` uses your own
compilers instead. See [docs/DEVELOPMENT.md](docs/DEVELOPMENT.md).

## Other docs

- [docs/CONVENTIONS.md](docs/CONVENTIONS.md): rules for writing a library here
- [docs/MIGRATION.md](docs/MIGRATION.md): renames in 2.0 and 3.0
- [CHANGELOG.md](CHANGELOG.md)

## License

[MPL-2.0](LICENSE). You can use the headers unmodified in any project, proprietary ones included.
Changes to the headers themselves must be published under the same license.
