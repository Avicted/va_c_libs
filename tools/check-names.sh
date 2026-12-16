#!/bin/sh
# SPDX-License-Identifier: MPL-2.0
# Enforces docs/CONVENTIONS.md section 2 on every include/va_*.h: the implementation exports only
# va_<mod>_* symbols, and the header defines only VA_<MOD>_* macros (plus its include guard and a
# short allow list of platform feature macros). Usage: tools/check-names.sh [cc]
set -eu
CC=${1:-gcc}
cd "$(dirname "$0")/.."
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
fail=0
# header basename -> module prefix (only where they differ)
modname() {
	case "$1" in string) echo str ;; *) echo "$1" ;; esac
}
ALLOW='_DEFAULT_SOURCE MAP_ANONYMOUS MAP_NORESERVE WIN32_LEAN_AND_MEAN NOMINMAX VA_STRING_IMPLEMENTATION'
for h in include/va_*.h; do
	base=${h#include/va_}
	base=${base%.h}
	mod=$(modname "$base")
	MOD=$(echo "$mod" | tr '[:lower:]' '[:upper:]')
	guard="VA_$(echo "$base" | tr '[:lower:]' '[:upper:]')_H"

	printf '#define VA_%s_IMPLEMENTATION\n#include "va_%s.h"\n' "$MOD" "$base" >"$tmp/impl.c"
	$CC -std=c11 -Iinclude -c "$tmp/impl.c" -o "$tmp/impl.o"
	bad=$(nm --defined-only --extern-only "$tmp/impl.o" | awk '{print $3}' | grep -vE "^va_${mod}_" || true)
	if [ -n "$bad" ]; then
		echo "names: $h exports symbols outside va_${mod}_*:"
		echo "$bad" | sed 's/^/    /'
		fail=1
	fi

	badm=$(sed -nE 's/^[[:space:]]*#[[:space:]]*define[[:space:]]+([A-Za-z_][A-Za-z_0-9]*).*/\1/p' "$h" | sort -u |
		grep -vE "^VA_${MOD}_|^${guard}\$" || true)
	for a in $ALLOW; do badm=$(echo "$badm" | grep -vx "$a" || true); done
	if [ -n "$badm" ]; then
		echo "names: $h defines macros outside VA_${MOD}_*:"
		echo "$badm" | sed 's/^/    /'
		fail=1
	fi
done
[ "$fail" -eq 0 ] && echo "names: ok"
exit "$fail"
