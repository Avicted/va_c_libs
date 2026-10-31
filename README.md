# va_c_libs: victor's C library

Single-header (stb-style) C libraries, maintained in one place:

| Header | What it is | Needs |
|--------|------------|-------|
| [`include/va_arena.h`](include/va_arena.h) | Arena allocator: fixed or reserved (`mmap`/`VirtualAlloc`) arenas, temp scopes, in-place `arena_realloc`, ASan poisoning | C99 (C11 for the aligned helpers) |
| [`include/va_string.h`](include/va_string.h) | String views (`va_str_t`), growable builders (`va_builder_t`), split/parse/search helpers, optional arena-backed builders | C99 |

Use them by copying the header(s) into your project: see [docs/VENDORING.md](docs/VENDORING.md).
In exactly one translation unit per header:

```c
#define VA_ARENA_IMPLEMENTATION
#include "va_arena.h"
#define VA_STRING_IMPLEMENTATION
#include "va_string.h"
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

`make ports` runs all of them. The string library's cmocka tests run on the native targets only.

Embedded recipe: define `VA_ARENA_NO_VM` (no `mmap`/`VirtualAlloc`; `arena_create_reserve` returns
`NULL`) and point `VA_ARENA_MALLOC`/`VA_ARENA_REALLOC`/`VA_ARENA_FREE` at your own pool, then use
fixed arenas (`arena_create`). `tests/embedded_smoke.c` is a complete example. Float parsing does
not depend on the C locale, so `"1.5"` parses the same on every machine.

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
tools/changelog.sh  builds CHANGELOG.md from conventional commits + version tags
docker/             dev image
```

`CHANGELOG.md` is generated (`make changelog`; `make new-version` does it for you), so don't edit it
by hand (entries from before 1.3.0 live in `tools/changelog-legacy.md`). `feat`, `fix`, `perf`, `docs`, `refactor`, `build`, `ci`, `test` and `style` commits are listed;
`chore` is not, and `!` or a `BREAKING CHANGE:` footer puts a commit under "Breaking changes".

MPL-2.0 licensed, see [LICENSE](LICENSE): modified versions of these files must be published under
the same license; using the headers unmodified in any project, including proprietary ones, is fine.
