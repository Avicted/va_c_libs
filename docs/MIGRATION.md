# Migration

## From 2.x to 3.0

3.0 gives every library one prefix, `va_<mod>_`, so nothing collides with `<stdarg.h>` or with
other code (rules: [CONVENTIONS.md](CONVENTIONS.md)). Header versions are also available as
`VA_ARENA_VERSION` and `VA_STR_VERSION`.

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

## From 1.x to 2.0

2.0 renames the public types to snake_case with a `_t` suffix. Functions and macros are unchanged.

| 1.x | 2.0 |
|-----|-----|
| `Arena` | `arena_t` |
| `ArenaTemp` | `arena_temp_t` |
| `VaStr` | `va_str_t` |
| `VaBuilder` | `va_builder_t` |

A word-boundary `sed` over your code does it:

```sh
sed -i -E 's/\bArenaTemp\b/arena_temp_t/g; s/\bArena\b/arena_t/g; s/\bVaStr\b/va_str_t/g; s/\bVaBuilder\b/va_builder_t/g'
```

Check the diff, since `Arena` also appears in comments and strings. Then continue with the 3.0
table above.
