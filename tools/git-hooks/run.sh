#!/bin/sh
# Runs the prek (pre-commit) hooks of one git stage inside the dev image (so the host needs only
# docker), or directly when already in the container (VA_IN_CONTAINER=1).
# Usage: tools/git-hooks/run.sh <pre-commit|commit-msg|pre-push> [args git passes to the hook]
set -eu

stage=$1
shift

root=$(git rev-parse --show-toplevel)
cd "$root"

case "$stage" in
commit-msg) set -- --hook-stage commit-msg --commit-msg-filename "$1" ;;
pre-push) set -- --hook-stage pre-push --all-files ;; # git passes remote name and url: not files
*) set -- --hook-stage "$stage" ;;
esac

if [ -n "${VA_IN_CONTAINER:-}" ]; then
	exec prek run --show-diff-on-failure "$@"
fi

image=${DEV_IMAGE:-va-c-libs-dev}
docker image inspect "$image" >/dev/null 2>&1 \
	|| docker build -q -t "$image" -f docker/Dockerfile.development docker >/dev/null
mkdir -p build-docker/home

# A partial commit (git commit <path>, as make new-version does) runs the hooks against a temporary
# index named by GIT_INDEX_FILE; without it prek would see the repo's locked, real index.
if [ -n "${GIT_INDEX_FILE:-}" ]; then
	case "$GIT_INDEX_FILE" in
	"$root"/*) index=/workspaces/va_c_libs/${GIT_INDEX_FILE#"$root"/} ;;
	*) index=$GIT_INDEX_FILE ;;
	esac
	exec docker run --rm --init \
		--user "$(id -u):$(id -g)" -e HOME=/workspaces/va_c_libs/build/home -e "GIT_INDEX_FILE=$index" \
		-v "$root:/workspaces/va_c_libs" -v "$root/build-docker:/workspaces/va_c_libs/build" \
		"$image" prek run --show-diff-on-failure "$@"
fi

exec docker run --rm --init \
	--user "$(id -u):$(id -g)" -e HOME=/workspaces/va_c_libs/build/home \
	-v "$root:/workspaces/va_c_libs" -v "$root/build-docker:/workspaces/va_c_libs/build" \
	"$image" prek run --show-diff-on-failure "$@"
