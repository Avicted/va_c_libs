# va_c_libs: victor's C library

Single-header (stb-style) C libraries, maintained in one place:

| Header | What it is | Needs |
|--------|------------|-------|
| [`include/va_arena.h`](include/va_arena.h) | Arena allocator: fixed or reserved (`mmap`/`VirtualAlloc`) arenas, temp scopes, in-place `va_arena_realloc`, ASan poisoning | C99 (C11 for the aligned helpers) |
| [`include/va_string.h`](include/va_string.h) | String views (`va_str_t`), growable builders (`va_str_builder_t`), split/parse/search helpers, optional arena-backed builders | C99 |
| [`include/va_hash.h`](include/va_hash.h) | FNV-1a (32/64-bit), a fast seeded 64-bit hash, an integer mixer and `va_hash_combine`; results are the same on every platform | C99 |
| [`include/va_vec.h`](include/va_vec.h) | Typed growable array (`VA_VEC_T(type)`): push/pop/insert/remove/resize, overflow-checked, optional arena-backed storage | C99 |
| [`include/va_map.h`](include/va_map.h) | Hash map with fixed-size keys and values (open addressing, backward-shift delete, no tombstones), custom hash/eq, optional arena storage | C99 |
| [`include/va_bits.h`](include/va_bits.h) | Bit ops (popcount, clz/ctz, rotate, pow2, log2), byte swaps and endian-independent load/store, bit fields, and a growable bitset with optional arena storage | C99 |
| [`include/va_dsp.h`](include/va_dsp.h) | Audio signal basics on `float` samples: dB/gain/pan/mix/clip, conversion to and from u8/s16/s24/s32 and interleaving, RBJ biquad filters (low/high/band pass, notch, peak, shelves, all-pass) and a parameter smoother; allocates nothing, needs libm | C99 |
| [`include/va_test.h`](include/va_test.h) | Unit-test harness with no dependencies: `VA_TEST_CASE` lists, assertions (true/false, int, pointer, string, memory) that print file:line and the values, a pass/fail summary; no `setjmp`, no allocation, output through `VA_TEST_PRINTF` | C99, `<stdio.h>` |

Use them by copying the header(s) into your project: see [docs/VENDORING.md](docs/VENDORING.md).
Rules for writing a new library (naming, errors, memory, testing bar, roadmap):
[docs/CONVENTIONS.md](docs/CONVENTIONS.md).
In exactly one translation unit per header:

```c
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_STR_IMPLEMENTATION
#include "va_string.h"
#define VA_HASH_IMPLEMENTATION
#include "va_hash.h"
#define VA_VEC_IMPLEMENTATION
#include "va_vec.h"
#define VA_MAP_IMPLEMENTATION
#include "va_map.h"
#define VA_BITS_IMPLEMENTATION
#include "va_bits.h"
#define VA_DSP_IMPLEMENTATION
#include "va_dsp.h"
#define VA_TEST_IMPLEMENTATION
#include "va_test.h"
```

## Platforms

| Target | How it is tested | Notes |
|--------|------------------|-------|
| Linux x86-64, gcc and clang | `make test`, `asan`, `valgrind`, `fuzz`, `cov` | the full suite, C99 to C23 (`make test-stds`) |
| 32-bit x86 | `make test-m32` | `size_t` width, alignment and the overflow guards |
| C++11 / 17 / 20 | `make test-cxx` (g++ and clang++, `-Werror -Wpedantic`) | include the headers from a C++ engine; `VA_LIT` uses a braced `va_str_t{...}` there |
| Windows (mingw-w64) | `make test-mingw`, run under wine | the `VirtualAlloc` reserve path |
| Embedded, no OS paging | `make test-embedded`: `VA_ARENA_NO_VM` and an arena in a static pool | runs natively, 64 and 32-bit |
| ARM Cortex-M4 | `make test-arm`: compile and link with `arm-none-eabi-gcc` | built, not run |

`make ports` runs all of them. Every library suite, the string and out-of-memory tests included, runs on the ports (the ARM build is compile and link only); only the vendored commit checker still uses cmocka, on the native targets.

Embedded recipe: define `VA_ARENA_NO_VM` (no `mmap`/`VirtualAlloc`; `va_arena_create_reserve` returns
`NULL`) and point `VA_ARENA_MALLOC`/`VA_ARENA_REALLOC`/`VA_ARENA_FREE` at your own pool, then use
fixed arenas (`va_arena_create`). `tests/embedded_smoke.c` is a complete example. Float parsing does
not depend on the C locale, so `"1.5"` parses the same on every machine.

## Upgrading from 2.x

3.0 gives every library one prefix, `va_<mod>_`, so nothing collides with `<stdarg.h>` or with
other code (rules: [docs/CONVENTIONS.md](docs/CONVENTIONS.md)). Header versions are now also
available as `VA_ARENA_VERSION` and `VA_STR_VERSION`.

| 2.x | 3.0 |
|-----|-----|
| `arena_*`, `arena_t`, `arena_temp_t` | `va_arena_*`, `va_arena_t`, `va_arena_temp_t` |
| `VA_PUSH_ARRAY`, `VA_PUSH_ARRAY_ZERO`, `VA_PUSH_STRUCT`, `VA_PUSH_STRUCT_ZERO` | `VA_ARENA_PUSH_*` |
| `va_<fn>` string functions (`va_eq`, `va_trim`, `va_append`, `va_parse_int`, ...) | `va_str_<fn>` (`va_str_eq`, `va_str_trim`, `va_str_append`, `va_str_parse_int`, ...) |
| `va_str(cstr)`, `va_strn(p, n)`, `va_view(b)` | `va_str_from`, `va_str_from_n`, `va_str_view` |
| `va_builder_t`, `va_builder*()` | `va_str_builder_t`, `va_str_builder*()` |
| `VA_LIT`, `VA_FMT` | `VA_STR_LIT`, `VA_STR_FMT` |
| `VA_STRING_ARENA`, `VA_STRING_MALLOC`/`REALLOC`/`FREE` | `VA_STR_ARENA`, `VA_STR_MALLOC`/`REALLOC`/`FREE` |
| `VA_STRING_IMPLEMENTATION` | `VA_STR_IMPLEMENTATION` (the old spelling still works) |

The header file names are unchanged. `tools/migrate-3.0.sh FILE...` rewrites the identifiers in
place; review the diff.

## Upgrading from 1.x

2.0 renames the public types to snake_case with a `_t` suffix. Functions and macros are unchanged.

| 1.x | 2.0 |
|-----|-----|
| `Arena` | `arena_t` |
| `ArenaTemp` | `arena_temp_t` |
| `VaStr` | `va_str_t` |
| `VaBuilder` | `va_builder_t` |

A word-boundary `sed` over your code does it:
`sed -i -E 's/\bArenaTemp\b/arena_temp_t/g; s/\bArena\b/arena_t/g; s/\bVaStr\b/va_str_t/g; s/\bVaBuilder\b/va_builder_t/g'`.
Check the diff, since `Arena` also appears in comments and strings.

## Develop: only `make` + `docker` needed

Everything (compilers, clang-format, sanitizers, valgrind, prek) lives in
`docker/Dockerfile.development`; `make` builds the image on first use and runs every target in it
as your user. Run `make` to list the targets. Compiling and testing run in parallel with all
cores but one (`JOBS=n` overrides).

```sh
make hooks       # once per clone: pre-commit, commit-msg and pre-push hooks (prek, in docker too)
make test        # unit tests with gcc and clang, -Wall -Wextra -Werror -Wpedantic ..., and the examples
make asan        # the same under AddressSanitizer + UBSan (gcc and clang)
make valgrind    # the plain binaries under valgrind, leaks fail
make cov         # line coverage of include/, gated at COV_MIN (default 97)
make fuzz        # libFuzzer (clang) on the parsers and the arena, FUZZ_TIME=60 seconds each; `make test` replays the seed corpora
make names       # every header exports and defines only its own va_<mod>_ / VA_<MOD>_ names
make test-stds   # both headers under c99, c11, c17, c23
make ports       # 32-bit, C++, embedded (no VM), ARM Cortex-M and Windows (wine) builds, see Platforms
make analyze     # gcc -fanalyzer + clang-tidy
make format      # clang-format (make format-check only verifies)
make check       # all of the above plus the prek hooks
make shell       # a shell in the dev image
```

`NATIVE=1 make <target>` uses the host toolchain instead of docker.
`make -f Makefile.pre-commit` runs the [prek](https://github.com/j178/prek) hooks and the commit checker over a ref range
(`pre-commit-pr-run`, `commit-check`, both take `FROM_REF=` and `TO_REF=`).

### VSCode

Open the folder and choose **Reopen in Container** (`.devcontainer/`). clangd, format-on-save,
build/test/asan/valgrind tasks and gdb launch configs for every test binary and example are set up
in `.vscode/`. Without the devcontainer, the tasks still work: they call `make`, which uses docker.

### Commits

Commit subjects must follow [Conventional Commits](https://www.conventionalcommits.org/)
(`feat(arena): ...`, `fix: ...`). The `commit-msg` hook enforces it with the vendored
[`tools/commit-checker`](tools/commit-checker) (a C program, built and unit-tested here; upstream
`c-commit-checker`, see `tools/commit-checker/UPSTREAM`). It also dogfoods `va_string.h`.

## Examples

`make examples` builds `examples/` into `build/examples/`; `make test` also runs them:

- `arena_basic`: create, allocate, destroy.
- `arena_aligned`: aligned allocations (C11).
- `arena_lifetimes`: a **permanent** arena for data that lives the whole program, and a **scratch**
  arena reset every frame / loop iteration: no `malloc`/`mmap` per iteration, just
  `arena_reset(scratch)`. Also shows `arena_temp_begin`/`arena_temp_end`.
- `string_views`: `va_str_t` views, no allocation: split lines, trim, `va_cut` a `key = value` config,
  parse integers / doubles / bools, slice a path.
- `string_builder`: `va_builder_t`: `va_appendf`, `va_pad_right`, `va_join`, `va_replace_all`,
  `va_to_upper`, JSON escaping and hex encoding.
- `string_arena`: `VA_STRING_ARENA`: builders whose storage lives in a scratch arena that is reset
  every iteration.

## Layout

```
include/            the libraries
tests/              cmocka tests (va_string), self-running tests (va_arena), out-of-memory sweeps (test_va_oom), c99..c23 smoke test
tests/fuzz/         libFuzzer harnesses and their seed corpora (a crash found: copy it into the corpus)
examples/           arena and string examples
tools/commit-checker/  vendored conventional-commit checker
tools/git-hooks/    git hook shims that run prek in docker
tools/check-names.sh  enforces the naming conventions
tools/migrate-3.0.sh  rewrites 2.x identifiers to the 3.0 names
tools/changelog.sh  builds CHANGELOG.md from conventional commits + version tags
docker/             dev image
```

`CHANGELOG.md` is generated (`make changelog`; `make new-version` does it for you), so don't edit it
by hand (entries from before 1.3.0 live in `tools/changelog-legacy.md`). `feat`, `fix`, `perf`, `docs`, `refactor`, `build`, `ci`, `test` and `style` commits are listed;
`chore` is not, and `!` or a `BREAKING CHANGE:` footer puts a commit under "Breaking changes".

MPL-2.0 licensed, see [LICENSE](LICENSE): modified versions of these files must be published under
the same license; using the headers unmodified in any project, including proprietary ones, is fine.
