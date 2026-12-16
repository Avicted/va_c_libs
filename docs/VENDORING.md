# Using the libraries in another project

Copy the headers you need (`include/va_arena.h`, `include/va_string.h`, `include/va_hash.h`, `include/va_vec.h`, `include/va_map.h`, `include/va_bits.h`, `include/va_dsp.h`, `include/va_test.h`) into the project (e.g. `third_party/va/`)
and stamp the version next to them so the copy can be traced back:

```sh
cp path/to/va_c_libs/include/va_*.h third_party/va/
echo "https://github.com/Avicted/va_c_libs $(git -C path/to/va_c_libs rev-parse HEAD) ($(date +%F))" > third_party/va/VERSION
```

Never edit a vendored copy: fix it here, bump `VERSION`, and re-copy. Exclude the copy from your
formatter and linters.

The headers are MPL-2.0: using them unmodified is fine in any project, proprietary included. If
you distribute a modified copy, the modified header must be published under MPL-2.0 as well.

`va_string.h` can store builders in a `va_arena.h` arena: define `VA_STR_ARENA` for every
translation unit that includes it, and link the `va_arena.h` implementation. Its allocator can be
replaced with `VA_STR_MALLOC`/`VA_STR_REALLOC`/`VA_STR_FREE` (all three or none), which is
how SDL-based projects use `SDL_malloc` without editing the header.

`va_vec.h` can keep its storage in an arena the same way: define `VA_VEC_ARENA` for every
translation unit that shares a vector type (it adds an `arena` field to `VA_VEC_T`), and replace
its allocator with `VA_VEC_MALLOC`/`VA_VEC_REALLOC`/`VA_VEC_FREE`. `va_map.h` works alike:
`VA_MAP_ARENA` (adds an `arena` field to `va_map_t`) and `VA_MAP_MALLOC`/`VA_MAP_FREE`.
`va_bits.h` too, for its bitset: `VA_BITS_ARENA` and `VA_BITS_MALLOC`/`VA_BITS_REALLOC`/`VA_BITS_FREE`;
its scalar functions need no implementation and no configuration.
`va_dsp.h` needs no configuration and allocates nothing; link it with `-lm`.
`va_test.h` needs no configuration and allocates nothing; it prints through `printf` unless you define
`VA_TEST_PRINTF` first. Only your test code needs it, so keep it out of production builds.
