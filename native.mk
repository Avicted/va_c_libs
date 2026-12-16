# The targets that run on the toolchain itself: included by the Makefile when make runs on the
# host with NATIVE=1, and always inside the dev container (docker/Dockerfile.development).
VERSION := $(shell cat VERSION)
COV_MIN ?= 97

# Parallel jobs: all cores but one (the same formula as the Makefile). Every recipe below is split
# per binary / file, so -j has something to spread.
JOBS ?= $(shell n=$$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2); [ $$n -gt 1 ] && echo $$((n - 1)) || echo 1)
MAKEFLAGS += -j$(JOBS) --output-sync=target

WARN    := -Wall -Wextra -Werror -Wpedantic -Wshadow -Wformat=2 -Wundef -Wcast-qual \
           -Wstrict-prototypes -Wmissing-prototypes -Wdouble-promotion
CFLAGS  := -std=c11 -g -O0 $(WARN) -D_DEFAULT_SOURCE -Iinclude
SAN     := -fsanitize=address,undefined -fno-sanitize-recover=all -fno-omit-frame-pointer

# The vendored commit checker is built as shipped: its own flags, still -Werror.
CK         := tools/commit-checker
CK_FLAGS   := -std=c11 -g -O0 -Wall -Wextra -Werror -Iinclude -I$(CK)/include -DCHECK_COMMITS_VERSION='"$(shell cat $(CK)/VERSION)"'
CK_LIB     := $(filter-out $(CK)/src/main.c,$(wildcard $(CK)/src/*.c))
CK_TESTS   := $(basename $(notdir $(wildcard $(CK)/tests/test_*.c)))

# commit-check range: FROM_REF defaults to origin/master when that exists, else all of TO_REF.
FROM_REF ?=
TO_REF   ?= HEAD

# Variants: tag -> compiler and sanitizer flags. valgrind uses the plain gcc binaries.
VARIANTS := gcc clang gcc-asan clang-asan
cc_gcc        := gcc
cc_clang      := clang
cc_gcc-asan   := gcc
cc_clang-asan := clang
fl_gcc        :=
fl_clang      :=
fl_gcc-asan   := $(SAN)
fl_clang-asan := $(SAN)

# Tests that need nothing but their own header: one pattern rule builds them, and they also run on
# the ports (m32, mingw). A new library adds its tests/test_va_<mod>.c name here.
STANDALONE_TESTS := test_va_arena test_va_hash test_va_vec test_va_map test_va_bits test_va_bits_portable test_va_dsp test_va_test test_va_oom
# The string suites share tests/impl.c, which instantiates va_arena, va_string and va_test.
STRING_TESTS     := test_va_string test_va_string_core test_va_string_arena
LIB_TESTS  := $(STANDALONE_TESTS) $(STRING_TESTS)
EXAMPLES   := $(basename $(notdir $(wildcard examples/*.c)))

HEADERS := $(wildcard include/*.h)

# $(1)=tag. Rules for every binary of one variant.
define VARIANT_RULES
$(addprefix build/$(1)/,$(STANDALONE_TESTS)): build/$(1)/%: tests/%.c $(HEADERS)
	@mkdir -p $$(@D)
	$$(cc_$(1)) $$(CFLAGS) $$(fl_$(1)) $$< -o $$@ -lm

build/$(1)/test_va_bits build/$(1)/test_va_bits_portable: tests/test_va_bits.h

$(addprefix build/$(1)/,$(STRING_TESTS)): build/$(1)/%: tests/%.c tests/impl.c $(HEADERS)
	@mkdir -p $$(@D)
	$$(cc_$(1)) $$(CFLAGS) $$(fl_$(1)) -DVA_STR_ARENA tests/impl.c $$< -o $$@ -lm

build/$(1)/check_commits: $(CK)/src/main.c $$(CK_LIB) $$(wildcard $(CK)/include/*.h) $(HEADERS)
	@mkdir -p $$(@D)
	$$(cc_$(1)) $$(CK_FLAGS) $$(fl_$(1)) $(CK)/src/main.c $$(CK_LIB) -o $$@

$(foreach t,$(CK_TESTS),build/$(1)/ck_$(t)): build/$(1)/ck_%: $(CK)/tests/%.c $$(CK_LIB) $(CK)/tests/capture.h $$(wildcard $(CK)/include/*.h) $(HEADERS)
	@mkdir -p $$(@D)
	$$(cc_$(1)) $$(CK_FLAGS) $$(fl_$(1)) -D_POSIX_C_SOURCE=200809L -I$(CK)/tests $$< $$(CK_LIB) -o $$@ -lcmocka

# One phony target per binary, so -j runs them side by side.
RUN_$(1) := $(addprefix run-$(1)-,$(LIB_TESTS) $(addprefix ck_,$(CK_TESTS)) checker-cli)

.PHONY: run-$(1) $$(RUN_$(1))
run-$(1): $$(RUN_$(1))

$(addprefix run-$(1)-,$(LIB_TESTS)): run-$(1)-%: build/$(1)/%
	@echo "== $(1): $$*"; $$(ENV_$(1)) build/$(1)/$$*

$(addprefix run-$(1)-ck_,$(CK_TESTS)): run-$(1)-%: build/$(1)/%
	@echo "== $(1): $$*"; $$(ENV_$(1)) build/$(1)/$$*

run-$(1)-checker-cli: build/$(1)/check_commits
	@echo "== $(1): checker CLI"; $$(ENV_$(1)) sh $(CK)/tests/cli.sh build/$(1)/check_commits
endef
ENV_gcc        :=
ENV_clang      :=
ENV_gcc-asan   := ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
ENV_clang-asan := ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=halt_on_error=1:print_stacktrace=1
$(foreach v,$(VARIANTS),$(eval $(call VARIANT_RULES,$(v))))

# ---- build ---------------------------------------------------------------------------------

## build@Build: build the tests, examples and the commit checker with gcc into build/gcc/
.PHONY: build
build: $(addprefix build/gcc/,$(LIB_TESTS) check_commits) $(addprefix build/gcc/ck_,$(CK_TESTS)) examples

## examples@Build: build the arena examples into build/examples/
.PHONY: examples
examples: $(addprefix build/examples/,$(EXAMPLES))

build/examples/%: examples/%.c $(HEADERS)
	@mkdir -p $(@D)
	gcc $(CFLAGS) $< -o $@ -lm

# The examples run as part of `make test`, so they cannot rot.
RUN_EXAMPLES := $(addprefix run-example-,$(EXAMPLES))

.PHONY: $(RUN_EXAMPLES)
$(RUN_EXAMPLES): run-example-%: build/examples/%
	@echo "== example: $*"; build/examples/$* >/dev/null

## fuzz-build@Test: build the libFuzzer harnesses (clang) into build/fuzz/
FUZZ         := $(basename $(notdir $(wildcard tests/fuzz/fuzz_*.c)))
FUZZ_TIME    ?= 60
FUZZ_FLAGS   := -O1 -fsanitize=fuzzer,address,undefined -fno-sanitize-recover=all -DVA_STR_ARENA -Itests/fuzz

.PHONY: fuzz-build
fuzz-build: $(addprefix build/fuzz/,$(FUZZ))

build/fuzz/%: tests/fuzz/%.c tests/fuzz/fuzz.h $(HEADERS)
	@mkdir -p $(@D)
	clang $(CFLAGS) $(FUZZ_FLAGS) $< -o $@ -lm

## fuzz@Test: fuzz every harness for FUZZ_TIME seconds each (default 60); a crash lands in build/fuzz/ as crash-*
.PHONY: fuzz $(addprefix fuzz-,$(FUZZ))
fuzz: $(addprefix fuzz-,$(FUZZ))

# Fuzzes a scratch copy of the seed corpus, so the tree stays clean. To keep a crash as a regression
# test, copy build/fuzz/crash-* into tests/fuzz/corpus/<harness>/.
$(addprefix fuzz-,$(FUZZ)): fuzz-%: build/fuzz/%
	@echo "== fuzz: $* ($(FUZZ_TIME)s)"
	@rm -rf build/fuzz/work/$* && mkdir -p build/fuzz/work/$* && cp tests/fuzz/corpus/$*/* build/fuzz/work/$*/
	@build/fuzz/$* -max_total_time=$(FUZZ_TIME) -artifact_prefix=build/fuzz/ build/fuzz/work/$* >build/fuzz/$*.log 2>&1 \
		|| { tail -n 30 build/fuzz/$*.log; exit 1; }; tail -n 1 build/fuzz/$*.log

# `make test` replays the seed corpus (and any saved crashes) through every harness once.
RUN_FUZZ := $(addprefix run-fuzz-,$(FUZZ))

.PHONY: $(RUN_FUZZ)
$(RUN_FUZZ): run-fuzz-%: build/fuzz/%
	@echo "== fuzz corpus: $*"; build/fuzz/$* -runs=0 -artifact_prefix=build/fuzz/ tests/fuzz/corpus/$* >build/fuzz/$*.log 2>&1 \
		|| { tail -n 30 build/fuzz/$*.log; exit 1; }; tail -n 1 build/fuzz/$*.log

## clean@Build: remove build/
.PHONY: clean
clean:
	rm -rf build compile_commands.json

# ---- test ----------------------------------------------------------------------------------

## test@Test: unit tests (va_arena, va_string, the commit checker) with gcc and clang, run the examples and the fuzz corpora
.PHONY: test
test: run-gcc run-clang $(RUN_EXAMPLES) $(RUN_FUZZ)

## asan@Test: the same tests under ASan + UBSan with gcc and clang
.PHONY: asan
asan: run-gcc-asan run-clang-asan

## valgrind@Test: the plain gcc test binaries under valgrind (leaks and errors fail)
.PHONY: valgrind
VALGRIND_TESTS := $(LIB_TESTS) $(addprefix ck_,$(CK_TESTS))

valgrind: $(addprefix valgrind-,$(VALGRIND_TESTS))

.PHONY: $(addprefix valgrind-,$(VALGRIND_TESTS))
$(addprefix valgrind-,$(VALGRIND_TESTS)): valgrind-%: build/gcc/%
	@echo "== valgrind: $*"
	@valgrind -q --leak-check=full --show-leak-kinds=all --errors-for-leak-kinds=all \
		--error-exitcode=1 build/gcc/$*

## cov@Test: line coverage of include/, gated at COV_MIN percent
COV_RAN := $(addprefix build/cov/,$(addsuffix .ran,$(LIB_TESTS)))

$(addprefix build/cov/,$(STANDALONE_TESTS)): build/cov/%: tests/%.c $(HEADERS)
	@mkdir -p $(@D)
	gcc $(CFLAGS) --coverage $< -o $@ -lm

build/cov/test_va_bits build/cov/test_va_bits_portable: tests/test_va_bits.h

$(addprefix build/cov/,$(STRING_TESTS)): build/cov/%: tests/%.c tests/impl.c $(HEADERS)
	@mkdir -p $(@D)
	gcc $(CFLAGS) --coverage -DVA_STR_ARENA tests/impl.c $< -o $@ -lm

build/cov/%.ran: build/cov/%
	@cd build/cov && ./$* >/dev/null && touch $*.ran

.PHONY: cov
cov:
	rm -rf build/cov
	$(MAKE) --no-print-directory $(COV_RAN)
	gcovr -j $(JOBS) --root . --filter 'include/' --txt --print-summary --fail-under-line $(COV_MIN) build/cov

## test-stds@Test: both headers under c99, c11, c17 and c23
STDS := c99 c11 c17 c23
# gcc before 14 only knows c23 as c2x.
STD_FLAG_c23 := $(shell gcc -std=c23 -x c -fsyntax-only /dev/null 2>/dev/null && echo c23 || echo c2x)

.PHONY: test-stds $(addprefix stds-,$(STDS))
test-stds: $(addprefix stds-,$(STDS))

$(addprefix stds-,$(STDS)): stds-%: tests/test_stds.c $(HEADERS)
	@mkdir -p build/stds
	@echo "== -std=$(or $(STD_FLAG_$*),$*)"
	@gcc -std=$(or $(STD_FLAG_$*),$*) -g -O0 $(WARN) -D_DEFAULT_SOURCE -Iinclude $< -o build/stds/$* -lm
	@build/stds/$*

# ---- ports: other word sizes, languages and platforms -----------------------------------------
# Every suite except the vendored commit checker's runs on the ports: va_test needs nothing but the
# C library.

PORT_TESTS := test-m32 test-cxx test-embedded test-arm test-mingw

## ports@Test: the headers as 32-bit, C++, embedded (no VM), ARM Cortex-M (compile + link) and Windows (mingw under wine)
.PHONY: ports $(PORT_TESTS)
ports: $(PORT_TESTS)

## test-m32@Test: the arena suite and the standards smoke test as 32-bit x86 (size_t, alignment, overflow guards)
test-m32:
	@mkdir -p build/m32
	@echo "== m32: $(STANDALONE_TESTS) $(STRING_TESTS), test_stds"
	@for t in $(STANDALONE_TESTS); do gcc -m32 $(CFLAGS) tests/$$t.c -o build/m32/$$t -lm && build/m32/$$t >/dev/null || exit 1; done
	@for t in $(STRING_TESTS); do gcc -m32 $(CFLAGS) -DVA_STR_ARENA tests/impl.c tests/$$t.c -o build/m32/$$t -lm && build/m32/$$t >/dev/null || exit 1; done
	@gcc -m32 $(CFLAGS) tests/test_stds.c -o build/m32/test_stds -lm && build/m32/test_stds >/dev/null

## test-cxx@Test: the headers compiled as C++11, C++17 and C++20 with g++ and clang++
CXX_STDS  := c++11 c++17 c++20
CXXFLAGS  := -g -O0 -Wall -Wextra -Werror -Wpedantic -Wshadow -Wundef -D_DEFAULT_SOURCE -Iinclude
test-cxx: $(foreach c,g++ clang++,$(addprefix cxx-$(c)-,$(CXX_STDS)))

$(foreach c,g++ clang++,$(addprefix cxx-$(c)-,$(CXX_STDS))): cxx-%: tests/test_cxx.cpp $(HEADERS)
	@mkdir -p build/cxx
	@echo "== $(firstword $(subst -, ,$*)) -std=$(lastword $(subst -, ,$*))"
	@$(firstword $(subst -, ,$*)) -std=$(lastword $(subst -, ,$*)) $(CXXFLAGS) $< -o build/cxx/$* && build/cxx/$* >/dev/null
.PHONY: $(foreach c,g++ clang++,$(addprefix cxx-$(c)-,$(CXX_STDS)))

## test-embedded@Test: VA_ARENA_NO_VM with an arena backed by a static pool, as 64-bit and 32-bit
test-embedded:
	@mkdir -p build/embedded
	@echo "== embedded: gcc, gcc -m32, clang, and the string suites"
	@gcc $(CFLAGS) tests/embedded_smoke.c -o build/embedded/gcc && build/embedded/gcc >/dev/null
	@gcc -m32 $(CFLAGS) tests/embedded_smoke.c -o build/embedded/gcc32 && build/embedded/gcc32 >/dev/null
	@clang $(CFLAGS) tests/embedded_smoke.c -o build/embedded/clang && build/embedded/clang >/dev/null
	@for t in $(STRING_TESTS); do gcc $(CFLAGS) -DVA_STR_ARENA -DVA_ARENA_NO_VM tests/impl.c tests/$$t.c -o build/embedded/$$t -lm && build/embedded/$$t >/dev/null || exit 1; done
	@for t in $(STRING_TESTS); do gcc -m32 $(CFLAGS) -DVA_STR_ARENA -DVA_ARENA_NO_VM tests/impl.c tests/$$t.c -o build/embedded/$${t}32 -lm && build/embedded/$${t}32 >/dev/null || exit 1; done

## test-arm@Test: ARM Cortex-M4 (arm-none-eabi-gcc): the NO_VM smoke test and both headers compile and link
ARM_CC    := arm-none-eabi-gcc
ARM_FLAGS := -std=c11 -Os -mcpu=cortex-m4 -mthumb -Wall -Wextra -Werror -Wpedantic -Iinclude --specs=nosys.specs
test-arm:
	@if ! command -v $(ARM_CC) >/dev/null 2>&1; then \
		if [ -n "$$VA_IN_CONTAINER" ]; then echo "test-arm: $(ARM_CC) is missing from the dev image"; exit 1; fi; \
		echo "== arm: SKIPPED ($(ARM_CC) not installed; the dev image has it)"; exit 0; fi; \
	mkdir -p build/arm; echo "== arm: cortex-m4"; \
	$(ARM_CC) $(ARM_FLAGS) tests/embedded_smoke.c -o build/arm/embedded_smoke.elf && \
	$(ARM_CC) $(ARM_FLAGS) -DVA_ARENA_NO_VM tests/test_stds.c -o build/arm/test_stds.elf -lm && \
	for t in $(STRING_TESTS) test_va_test; do \
		$(ARM_CC) $(ARM_FLAGS) -DVA_STR_ARENA -DVA_ARENA_NO_VM $$([ $$t = test_va_test ] || echo tests/impl.c) tests/$$t.c -o build/arm/$$t.elf -lm || exit 1; done

## test-mingw@Test: every library suite and the standards smoke test built for Windows (mingw-w64), run under wine
MINGW_CC := x86_64-w64-mingw32-gcc
WINE := $(or $(shell command -v wine 2>/dev/null),$(shell command -v wine64 2>/dev/null),$(wildcard /usr/lib/wine/wine64),wine)
test-mingw:
	@mkdir -p build/mingw
	@echo "== mingw: $(STANDALONE_TESTS) $(STRING_TESTS), test_stds (wine)"
	@for t in $(STANDALONE_TESTS); do $(MINGW_CC) -std=c11 -g -O0 -Wall -Wextra -Werror -Wpedantic -Iinclude tests/$$t.c -o build/mingw/$$t.exe || exit 1; done
	@for t in $(STRING_TESTS); do $(MINGW_CC) -std=c11 -g -O0 -Wall -Wextra -Werror -Wpedantic -Iinclude -DVA_STR_ARENA tests/impl.c tests/$$t.c -o build/mingw/$$t.exe || exit 1; done
	@$(MINGW_CC) -std=c11 -g -O0 -Wall -Wextra -Werror -Wpedantic -Iinclude tests/test_stds.c -o build/mingw/test_stds.exe
	@export WINEDEBUG=-all WINEPREFIX=$$PWD/build/mingw/wine; \
		for t in $(STANDALONE_TESTS) $(STRING_TESTS) test_stds; do $(WINE) build/mingw/$$t.exe >/dev/null || exit 1; done

# ---- quality -------------------------------------------------------------------------------

FIRST_PARTY := include/*.h tests/*.h tests/*.c tests/*.cpp tests/fuzz/*.c tests/fuzz/*.h examples/*.c

## format@Quality: clang-format every first-party C source in place (the vendored checker is excluded)
.PHONY: format
format:
	clang-format -i $(FIRST_PARTY)

## format-check@Quality: fail if any first-party C source is not clang-formatted
.PHONY: format-check
format-check:
	clang-format --dry-run --Werror $(FIRST_PARTY)

## analyze@Quality: gcc -fanalyzer over the test TUs, then clang-tidy over tests and examples
ANALYZE_GCC_TESTS := tests/impl.c $(addprefix tests/,$(addsuffix .c,$(STANDALONE_TESTS)))
TIDY_TESTS        := tests/impl.c $(addprefix tests/,$(addsuffix .c,$(STANDALONE_TESTS) $(STRING_TESTS)))
EXAMPLE_SRCS      := $(wildcard examples/*.c)
ANALYZE_TARGETS   := $(addprefix analyze-gcc-,$(ANALYZE_GCC_TESTS) $(EXAMPLE_SRCS)) \
                     $(addprefix analyze-tidy-,$(TIDY_TESTS) $(EXAMPLE_SRCS))

.PHONY: analyze $(ANALYZE_TARGETS)
analyze: $(ANALYZE_TARGETS)

# The tests build the string library with VA_STR_ARENA; the examples choose for themselves.
$(addprefix analyze-gcc-,$(ANALYZE_GCC_TESTS)): analyze-gcc-%:
	@echo "analyze: gcc -fanalyzer $*"
	@gcc $(CFLAGS) -DVA_STR_ARENA -fanalyzer -c -o /dev/null $*
$(addprefix analyze-gcc-,$(EXAMPLE_SRCS)): analyze-gcc-%:
	@echo "analyze: gcc -fanalyzer $*"
	@gcc $(CFLAGS) -fanalyzer -c -o /dev/null $*

$(addprefix analyze-tidy-,$(TIDY_TESTS)): analyze-tidy-%:
	@echo "analyze: clang-tidy $*"
	@clang-tidy --quiet $* -- $(CFLAGS) -DVA_STR_ARENA
$(addprefix analyze-tidy-,$(EXAMPLE_SRCS)): analyze-tidy-%:
	@echo "analyze: clang-tidy $*"
	@clang-tidy --quiet $* -- $(CFLAGS)

## names@Quality: check the va_<mod>_ naming rules of docs/CONVENTIONS.md on every header
.PHONY: names
names:
	tools/check-names.sh gcc

## lint@Quality: run the prek (pre-commit) hooks on every file
.PHONY: lint
lint:
	git ls-files -co --exclude-standard | xargs -r prek run --show-diff-on-failure --files

## commit-check@Quality: check the commit subjects in FROM_REF..TO_REF against Conventional Commits
.PHONY: commit-check
commit-check: build/gcc/check_commits
	@if ! git rev-parse -q --verify HEAD >/dev/null; then \
		echo "commit-check: no commits yet, nothing to check"; exit 0; fi; \
	from='$(FROM_REF)'; \
	[ -n "$$from" ] || from=origin/master; \
	if git rev-parse -q --verify "$$from^{commit}" >/dev/null; then range="$$from..$(TO_REF)"; \
	else echo "commit-check: no $$from, checking all of $(TO_REF)"; range='$(TO_REF)'; fi; \
	git log --format='%h %s' "$$range" | build/gcc/check_commits

## check@Quality: everything: format, tests, ASan, valgrind, coverage, standards, analysis, lint
.PHONY: check
check:
	$(MAKE) --no-print-directory format-check
	$(MAKE) --no-print-directory names
	$(MAKE) --no-print-directory test
	$(MAKE) --no-print-directory asan
	$(MAKE) --no-print-directory valgrind
	$(MAKE) --no-print-directory cov
	$(MAKE) --no-print-directory test-stds
	$(MAKE) --no-print-directory ports
	$(MAKE) --no-print-directory analyze
	$(MAKE) --no-print-directory lint
