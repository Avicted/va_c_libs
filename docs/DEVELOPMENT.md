# Development

Everything runs in a Docker image (`docker/Dockerfile.development`) with the compilers,
clang-format, sanitizers, valgrind and the hook tooling. `make` builds the image on first use and
runs each target in it as your user, so a machine needs only `make` and `docker`.
`NATIVE=1 make <target>` uses the host toolchain instead. Tests use all cores but one; `JOBS=n`
overrides that.

## Targets

Run `make` to list them all. The common ones:

| Target | What it does |
|--------|--------------|
| `make test` | Unit tests with gcc and clang (`-Wall -Wextra -Werror -Wpedantic` and more), the examples, and a replay of the fuzz seed corpora |
| `make asan` | The same under AddressSanitizer and UBSan |
| `make valgrind` | The plain binaries under valgrind; leaks fail |
| `make cov` | Line coverage of `include/`, failing below `COV_MIN` (default 97) |
| `make fuzz` | libFuzzer on the string parsers, arena, map, bits and dsp, `FUZZ_TIME` seconds each (default 60) |
| `make test-stds` | Every header under C99, C11, C17 and C23 |
| `make ports` | 32-bit, C++, embedded without VM, ARM Cortex-M and Windows under wine |
| `make names` | Checks that each header defines only its own `va_<mod>_` and `VA_<MOD>_` names |
| `make analyze` | `gcc -fanalyzer` and clang-tidy |
| `make format` | clang-format in place (`make format-check` only verifies) |
| `make check` | All of the above plus the hooks |
| `make shell` | A shell in the dev image |

A crash found by `make fuzz` lands in `build/fuzz/`. Copy it into `tests/fuzz/corpus/<harness>/`
to keep it as a regression test.

## Editor

Open the folder in VS Code and choose **Reopen in Container** (`.devcontainer/`). clangd,
format-on-save, build and test tasks and gdb launch configurations for every test and example are
set up in `.vscode/`. Without the devcontainer the tasks still work, because they call `make`.

## Commits and hooks

`make hooks` installs the pre-commit, commit-msg and pre-push hooks. They run
[prek](https://github.com/j178/prek) in the dev image, using `.pre-commit-config.yaml`:
formatting, shellcheck, hadolint and gitleaks on commit; tests, ASan and static analysis on push.
`make -f Makefile.pre-commit` runs the same hooks over a ref range (`FROM_REF=`, `TO_REF=`).

Commit subjects follow [Conventional Commits](https://www.conventionalcommits.org/), with the
library as the scope: `feat(vec): ...`, `fix(string): ...`. The commit-msg hook and
`make commit-check` enforce this with
[conventional-commits](https://github.com/Avicted/tools.conventional-commits) when that binary
is on your `PATH`, and are skipped otherwise.

## Releases and the changelog

`CHANGELOG.md` is generated from the commits and version tags; don't edit it by hand. Entries from
before 1.3.0 are in `tools/changelog-legacy.md`. `feat`, `fix`, `perf`, `docs`, `refactor`,
`build`, `ci`, `test` and `style` commits are listed, `chore` is not, and a `!` or a
`BREAKING CHANGE:` footer puts a commit under "Breaking changes".

`make new-version BUMP=major|minor|patch` bumps `VERSION`, regenerates the changelog, commits
and tags. Push the commit and that one tag (`git push origin HEAD vX.Y.Z`).

## Layout

| Path | Contents |
|------|----------|
| `include/` | The libraries |
| `tests/` | One test file per library, out-of-memory sweeps (`test_va_oom.c`), and the C99 to C23 and C++ smoke tests |
| `tests/fuzz/` | libFuzzer harnesses and their seed corpora |
| `examples/` | One or more complete programs per library; `make test` runs them |
| `tools/` | Changelog generator, name checker, 3.0 migration script, git hook shims |
| `docker/` | The dev image |
