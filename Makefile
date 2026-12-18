# Everything runs in a container, so a machine needs only make + docker (NATIVE=1 uses the local
# toolchain instead). Targets run in the dev image (docker/Dockerfile.development); the recipes
# themselves live in native.mk, which runs them with -j$(JOBS) (all cores but one).
DEV_IMAGE ?= va-c-libs-dev
VERSION   := $(shell cat VERSION)

COV_MIN ?= 97

# Parallel jobs: all cores but one.
JOBS ?= $(shell n=$$(getconf _NPROCESSORS_ONLN 2>/dev/null || echo 2); [ $$n -gt 1 ] && echo $$((n - 1)) || echo 1)

BOLD   := \033[1m
RESET  := \033[0m
CYAN   := \033[36m
YELLOW := \033[33m

.DEFAULT_GOAL := help

## help: Show available commands
.PHONY: help
help:
	@printf "\n$(BOLD)va_c_libs $(VERSION)$(RESET) (JOBS=n, default cores-1; NATIVE=1: no docker):\n"
	@for cat in Build Test Quality Hooks Release; do \
		printf "\n$(YELLOW)$(BOLD)%s$(RESET)\n" "$$cat"; \
		grep -hE "^## [^@:]+@$$cat: " Makefile native.mk | \
			sed -E 's/^## ([^@:]+)@[^:]+:[[:space:]]*(.*)/\1\t\2/' | \
			LC_ALL=C sort | \
			awk -F'\t' '{printf "  $(CYAN)%-16s$(RESET) %s\n", $$1, $$2}'; \
	done
	@printf "\n"

## hooks@Hooks: install the git hooks (pre-commit, commit-msg, pre-push); they run in the dev image
.PHONY: hooks
hooks:
	git config core.hooksPath tools/git-hooks

## changelog@Release: regenerate CHANGELOG.md from the conventional commits and version tags
.PHONY: changelog
changelog:
	@tools/changelog.sh > CHANGELOG.md.tmp && mv CHANGELOG.md.tmp CHANGELOG.md

## new-version@Release: bump VERSION (BUMP=major|minor|patch) on master, regenerate CHANGELOG.md, commit and tag vX.Y.Z
BUMP ?=
.PHONY: new-version
new-version:
	@case "$(BUMP)" in major|minor|patch) ;; \
		"") echo "new-version: specify the bump: make new-version BUMP=<major|minor|patch>"; exit 1;; \
		*) echo "new-version: BUMP must be major, minor or patch, not '$(BUMP)'"; exit 1;; esac
	@[ "$$(git rev-parse --abbrev-ref HEAD)" = master ] || { echo "new-version: releases are tagged from master only"; exit 1; }
	@git diff --quiet HEAD || { echo "new-version: the tree has uncommitted changes"; exit 1; }
	@old=$(VERSION); \
	major=$${old%%.*}; rest=$${old#*.}; minor=$${rest%%.*}; patch=$${rest#*.}; \
	case "$(BUMP)" in \
		major) major=$$((major + 1)); minor=0; patch=0;; \
		minor) minor=$$((minor + 1)); patch=0;; \
		patch) patch=$$((patch + 1));; \
	esac; \
	new=$$major.$$minor.$$patch; tag=v$$new; \
	if git rev-parse -q --verify "refs/tags/$$tag" >/dev/null; then echo "new-version: tag $$tag already exists"; exit 1; fi; \
	echo "$$new" > VERSION && \
	tools/changelog.sh "$$tag" > CHANGELOG.md && \
	git commit -q -m "chore(release): $$tag" VERSION CHANGELOG.md && \
	git tag -a "$$tag" -m "va_c_libs $$new" && \
	printf "$(CYAN)$$old -> $$new, tagged $$tag.$(RESET) Release it with: git push origin HEAD $$tag\n"

## undo-version@Release: undo the last new-version (drops its commit and tag), if HEAD is that unpushed release
.PHONY: undo-version
undo-version:
	@[ "$$(git rev-parse --abbrev-ref HEAD)" = master ] || { echo "undo-version: run it on master"; exit 1; }
	@git diff --quiet HEAD || { echo "undo-version: the tree has uncommitted changes"; exit 1; }
	@tag=v$(VERSION); \
	[ "$$(git rev-parse -q --verify "refs/tags/$$tag^{commit}")" = "$$(git rev-parse HEAD)" ] \
		|| { echo "undo-version: tag $$tag does not point at HEAD, so HEAD is not a release"; exit 1; }; \
	[ "$$(git log -1 --format=%s)" = "chore(release): $$tag" ] \
		|| { echo "undo-version: HEAD is not the 'chore(release): $$tag' commit"; exit 1; }; \
	if git rev-parse -q --verify '@{upstream}' >/dev/null && git merge-base --is-ancestor HEAD '@{upstream}'; then \
		echo "undo-version: $$tag is already pushed; revert it instead"; exit 1; fi; \
	git tag -d "$$tag" >/dev/null && git reset -q --hard HEAD~1 && \
	printf "$(CYAN)removed $$tag;$(RESET) VERSION is back to $$(cat VERSION)\n"

ifneq ($(or $(NATIVE),$(VA_IN_CONTAINER)),)

include native.mk

else

# ---- dev container -------------------------------------------------------------------------

# Builds go to build-docker/, bind-mounted over build/ (created first, or docker would create it
# as root), so they never mix with a native build/. HOME is inside it for the prek hook
# cache. --user replaces the image's `dev` user with yours so files stay yours.
WORKSPACE := /workspaces/va_c_libs
DEV_RUN = docker run --rm --init $(if $(shell [ -t 1 ] && echo y),-t) \
	--user $(shell id -u):$(shell id -g) -e HOME=$(WORKSPACE)/build/home \
	-v $(CURDIR):$(WORKSPACE) -v $(CURDIR)/build-docker:$(WORKSPACE)/build $(DEV_IMAGE)
DEV_MAKE = $(DEV_RUN) make JOBS=$(JOBS) COV_MIN=$(COV_MIN) $(if $(FUZZ_TIME),FUZZ_TIME=$(FUZZ_TIME)) $(if $(FROM_REF),FROM_REF=$(FROM_REF)) $(if $(TO_REF),TO_REF=$(TO_REF))

.PHONY: dev-image
dev-image:
	docker build -q -t $(DEV_IMAGE) -f docker/Dockerfile.development docker >/dev/null
	@mkdir -p build build-docker/home

## shell@Build: an interactive shell in the dev image
.PHONY: shell
shell: dev-image
	docker run --rm --init -it --user $(shell id -u):$(shell id -g) -e HOME=$(WORKSPACE)/build/home \
		-v $(CURDIR):$(WORKSPACE) -v $(CURDIR)/build-docker:$(WORKSPACE)/build $(DEV_IMAGE) bash

DEV_GOALS := names build examples test asan valgrind cov fuzz fuzz-build test-stds ports test-m32 test-cxx test-embedded test-arm test-mingw format format-check analyze lint commit-check check
.PHONY: $(DEV_GOALS)
$(DEV_GOALS): dev-image
	$(DEV_MAKE) $@

.PHONY: clean
clean:
	rm -rf build build-docker compile_commands.json

endif
