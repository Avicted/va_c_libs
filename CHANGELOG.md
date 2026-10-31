# Changelog

## 1.3.0

- `va_string.h` 0.2.0: `va_append_hex_decoded`, the inverse of `va_append_hex`. It reads hex digit pairs
  (either case), optionally separated by whitespace, `,` or `:`, and optionally `0x`-prefixed per byte.

## 1.2.0

(1.1.0 was an internal version and was never published.)

- License changed from MIT to MPL-2.0. Every source file now carries the MPL notice, so a copied
  header keeps its license.
- `va_string.h` header comment now says C99 (what it is tested against), not C17.
- Vendoring guide: drops the list of local copies and uses generic paths.

## 1.0.0

Consolidation of the previously copy-vendored libraries into one repository.

- `va_arena.h` 0.4, from `va_c_arena` @ e4becc8: reserved VM arenas, temp scopes, `arena_realloc`,
  zero/array pushes, string helpers, ASan poisoning.
- `va_string.h`, from `c-commit-checker` 0.1.0, with later fixes folded in: arena-backed `VaBuilder` (`VA_STRING_ARENA`), overflow-checked `va_reserve`,
  NUL-terminated fresh buffers, `va_replace_all` on an empty builder, NULL-data guards in
  `va_append`, `va_parse_long`, `va_append_hex`, `va_append_json_escaped`, `va_append_unescaped`.
- New in this repo: `printf` format attributes on `arena_vprintf` and `va_appendf`; `va_append`
  no longer `memcpy`s into a NULL buffer if `va_reserve` leaves none (found by `-fanalyzer`).
- Vendored `c-commit-checker` @ ec3e208.
- Tooling: dockerised build, gcc + clang, ASan/UBSan, valgrind, coverage, `-fanalyzer`, clang-tidy,
  clang-format, prek-run pre-commit hooks, devcontainer, `-j` (all cores but one) parallel tests.
- Examples for `va_string.h`: `string_views`, `string_builder`, `string_arena`; `make test` runs every example.
