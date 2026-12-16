# Conventions for va_c_libs libraries

Every library here is a single stb-style header that stands alone. These rules keep them
consistent, collision-free when several are included in one translation unit, and dependable.

## 1. Files

One header per library: `include/va_<mod>.h`. Layout, in order:

1. SPDX / MPL-2.0 notice.
2. Doc block: summary, Version, Usage, Configuration macros, Errors, Memory, Thread safety,
   Portability.
3. Public part: includes, version macros, config macros, types and prototypes, wrapped in
   `extern "C"` for C++.
4. `#ifdef VA_<MOD>_IMPLEMENTATION` with a `VA_<MOD>_IMPLEMENTED` guard so including the
   implementation twice is harmless.

Exactly one translation unit defines `VA_<MOD>_IMPLEMENTATION`.

## 2. Names

| Kind | Form | Example |
|------|------|---------|
| Function | `va_<mod>_<verb>[_<obj>]` | `va_arena_alloc`, `va_str_trim` |
| Type | `va_<mod>[_<thing>]_t` (struct tag `_s`) | `va_arena_t`, `va_str_builder_t` |
| Public macro | `VA_<MOD>_*` | `VA_ARENA_PUSH_ARRAY` |
| Internal function / variable | `va_<mod>__name` (double underscore) | `va_arena__align_up` |
| Internal macro | `VA_<MOD>__NAME` | `VA_ARENA__ASAN` |

- `<mod>` is short and unique: `arena`, `str`, `vec`, `map`, `bits`, `dsp`, `hash`, `utf8`, `b64`, `fs`,
  `time`, `log`, `proc`, `test`.
- Never follow a bare `va_` with a `<stdarg.h>` word (`va_start`, `va_end`, `va_copy`, `va_arg`,
  `va_list`).
- Nothing outside these forms may be defined, except the include guard and `_DEFAULT_SOURCE`.
  `tools/check-names.sh` (`make names`) enforces this.

## 3. Versioning

Each header defines `VA_<MOD>_VERSION_MAJOR`, `_MINOR`, `_PATCH` and a `VA_<MOD>_VERSION` string.
Header versions are semver and independent of the repo `VERSION`. Commit scope is `<mod>`
(`feat(vec): ...`).

## 4. Errors

- Functions return `bool` (or `NULL` for pointers); results come back through out-parameters.
- No `errno` contract, no `abort`, no printing (`va_test` is the exception: reporting is its job).
- `assert` only for documented programmer errors (undefined behaviour if violated).
- `NULL` handles are tolerated where that is cheap.

## 5. Memory

- A library that allocates provides `VA_<MOD>_MALLOC`, `VA_<MOD>_REALLOC`, `VA_<MOD>_FREE`
  (override all three or none).
- All size arithmetic is overflow-checked.
- No hidden global state.
- Arena integration is opt-in through `VA_<MOD>_ARENA`, never a hard dependency.

## 6. Portability

- Baseline is C99. Headers must also compile as C++11 and on 32-bit targets.
- OS-facing libraries support POSIX and Win32, with a `VA_<MOD>_NO_OS` stub mode where that makes
  sense.
- Small shared helpers (printf attribute, overflow add) are copied into each library under its own
  prefix rather than shared through a common header.

## 7. Definition of done

A library is not merged until it has:

- unit tests in `tests/test_va_<mod>.c`
- an out-of-memory sweep in `tests/test_va_oom.c`, if it allocates
- a libFuzzer harness and seed corpus for every parser or decoder
- an example in `examples/`
- an entry in `tests/test_stds.c` and `tests/test_cxx.cpp`
- `make check` and `make ports` passing, with coverage at or above `COV_MIN`
- a row in the README library table and platforms table

## 8. New-library checklist

- [ ] `include/va_<mod>.h` follows section 1, names follow section 2, `make names` passes
- [ ] version macros and doc block present
- [ ] errors, memory and portability rules followed
- [ ] tests, OOM sweep, fuzz harness, example, c99..c23 and C++ entries added
- [ ] README and `docs/VENDORING.md` updated
- [ ] `feat(<mod>): ...` commit, then a minor release

## Roadmap

Planned, in waves (a wave's libraries are built in the order listed):

1. Containers: `va_hash`, `va_vec`, `va_map`.
2. Infrastructure: `va_test` (done: the dependency-free test harness; the string and OOM tests use it
   and run on m32, mingw, embedded and ARM).
3. Text: `va_utf8`, `va_args` (CLI flags; replaces the hand-rolled `tools/commit-checker`
   options code).
4. Engine and embedded: `va_pool` (fixed-block allocator), `va_ring` (SPSC ring buffer),
   `va_rand` (PCG, xoshiro).
5. OS layer: `va_time`, `va_fs`, `va_proc`, `va_log` (POSIX and Win32, with `VA_<MOD>_NO_OS`).

Later: `va_b64`, `va_json`, `va_ini`, `va_thread` (threads, mutex, atomics shim).

`va_bits` is the public bit/byte API (popcount, clz/ctz, rotate, bswap, endian load/store, a
bitset). The other libraries still keep their own small private copies (section 6) rather than
depend on it.
