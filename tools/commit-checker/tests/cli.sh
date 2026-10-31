#!/bin/sh
# CLI-level tests: the paths in main.c that the parser unit tests cannot reach.
# Usage: tests/cli.sh [path-to-binary]

set -eu

BIN=${1:-build/check_commits}
TMP=$(mktemp -d)
trap 'rm -rf "$TMP"' EXIT

total=0
failures=0

# expect <description> <expected-exit> -- runs the remaining args, feeding
# $TMP/stdin if it exists, and captures output in $TMP/out.
expect()
{
	desc=$1
	want=$2
	shift 2

	total=$((total + 1))
	if [ -f "$TMP/stdin" ]; then
		"$@" <"$TMP/stdin" >"$TMP/out" 2>&1 && got=0 || got=$?
	else
		"$@" </dev/null >"$TMP/out" 2>&1 && got=0 || got=$?
	fi

	if [ "$got" != "$want" ]; then
		echo "FAIL: $desc: exit $got, expected $want" >&2
		sed 's/^/      /' "$TMP/out" >&2
		failures=$((failures + 1))
	fi
	rm -f "$TMP/stdin"
}

# contains <description> <pattern> -- asserts against the last captured output.
contains()
{
	total=$((total + 1))
	if ! grep -q "$2" "$TMP/out"; then
		echo "FAIL: $1: output did not match '$2'" >&2
		sed 's/^/      /' "$TMP/out" >&2
		failures=$((failures + 1))
	fi
}

export NO_COLOR=1

# --- stdin batch mode --------------------------------------------------------

printf 'abc1234 feat: good subject\n' >"$TMP/stdin"
expect "good batch" 0 "$BIN"

printf 'abc1234 feat: good\ndef5678 bad commit message\n' >"$TMP/stdin"
expect "bad batch" 1 "$BIN"

# A near-miss on the type is the common failure, so the hint must name the
# accepted types and say the scope is optional rather than only showing it.
printf 'abc1234 feature: a scopeless subject\n' >"$TMP/stdin"
expect "near-miss type rejected" 1 "$BIN"
contains "near-miss type rejected" 'Valid types are: feat, fix,'
contains "near-miss type rejected" 'are optional'

printf 'abc1234 feat: a scopeless subject\n' >"$TMP/stdin"
expect "scopeless subject accepted" 0 "$BIN"

expect "empty stdin warns but passes" 0 "$BIN"
contains "empty stdin warns but passes" '\[WARN\]'

printf 'nospacehere\n' >"$TMP/stdin"
expect "line without a hash separator" 1 "$BIN"
contains "line without a hash separator" 'Malformed input'

# An over-long subject must yield exactly one verdict: the tail of a truncated
# line must not be re-parsed as a second record.
{ printf 'abc1234 '; awk 'BEGIN { while (i++ < 4000) printf "x" }'; printf '\n'; } >"$TMP/stdin"
expect "over-long subject" 1 "$BIN"
total=$((total + 1))
if [ "$(grep -c 'ERROR' "$TMP/out")" != "1" ]; then
	echo "FAIL: over-long subject: expected exactly one ERROR line" >&2
	failures=$((failures + 1))
fi

# --- commit-msg file mode ----------------------------------------------------

printf 'feat: good subject\n\nbody text\n' >"$TMP/msg"
expect "good message file" 0 "$BIN" "$TMP/msg"

printf 'bad commit message\n' >"$TMP/msg"
expect "bad message file" 1 "$BIN" "$TMP/msg"

: >"$TMP/msg"
expect "empty message file" 1 "$BIN" "$TMP/msg"
contains "empty message file" 'Empty commit message'

expect "missing message file" 1 "$BIN" "$TMP/nonexistent"
contains "missing message file" 'Cannot open'

# --- author checks -----------------------------------------------------------

# Records are tab-separated: <hash> <name> <email> <G?> <subject>.
record()
{
	printf '%s\t%s\t%s\t%s\t%s\n' "$@" >"$TMP/stdin"
}

record abc1234 'Ada Lovelace' 'ada@example.com' G 'feat: good subject'
expect "author name and email match" 0 "$BIN" --author-name='^Ada ' --author-email='@example\.com$'

record abc1234 'Ada Lovelace' 'ada@example.com' G 'feat: good subject'
expect "author name does not match" 1 "$BIN" --author-name='^Grace '
contains "author name does not match" 'Author name does not match'

record abc1234 'Ada Lovelace' 'ada@evil.net' G 'feat: good subject'
expect "author email does not match" 1 "$BIN" --author-email='@example\.com$'
contains "author email does not match" 'Author email does not match'

# A good subject failing only an author check must not be told its syntax is wrong.
total=$((total + 1))
if grep -q 'Commit syntax must be' "$TMP/out"; then
	echo "FAIL: author-only failure printed the syntax hint" >&2
	failures=$((failures + 1))
fi

record abc1234 'Ada Lovelace' 'ada@example.com' G 'feat: good subject'
expect "signed commit accepted" 0 "$BIN" --require-signed

record abc1234 'Ada Lovelace' 'ada@example.com' N 'feat: good subject'
expect "unsigned commit rejected" 1 "$BIN" --require-signed
contains "unsigned commit rejected" 'no good, trusted signature'

# Signed but untrusted is still a failure.
record abc1234 'Ada Lovelace' 'ada@example.com' U 'feat: good subject'
expect "untrusted signature rejected" 1 "$BIN" --require-signed

# Every failing check reports, rather than only the first.
record abc1234 'Ada Lovelace' 'ada@evil.net' N 'bad commit message'
expect "all failing checks report" 1 "$BIN" --author-email='@example\.com$' --require-signed
contains "all failing checks report" 'Non-conventional commit'
contains "all failing checks report" 'Author email does not match'
contains "all failing checks report" 'no good, trusted signature'

# The plain record is not valid input once an author check is on.
printf 'abc1234 feat: good subject\n' >"$TMP/stdin"
expect "plain record in author mode" 1 "$BIN" --require-signed
contains "plain record in author mode" 'Malformed input'

# Tabs in the subject belong to the subject, not to a sixth field.
record abc1234 'Ada Lovelace' 'ada@example.com' G 'feat: a	tabbed subject'
expect "tabs in the subject" 0 "$BIN" --require-signed

# The legacy format keeps working untouched when no author flag is passed.
printf 'abc1234 feat: good subject\n' >"$TMP/stdin"
expect "plain record without author flags" 0 "$BIN"

# --- argument handling -------------------------------------------------------

expect "too many arguments" 2 "$BIN" a b
contains "too many arguments" 'usage:'

expect "unknown flag" 2 "$BIN" --nope
contains "unknown flag" 'usage:'

expect "invalid regex" 2 "$BIN" --author-name='['
contains "invalid regex" 'Invalid regex for --author-name'

printf 'feat: good subject\n' >"$TMP/msg"
expect "author checks with a message file" 2 "$BIN" --require-signed "$TMP/msg"
contains "author checks with a message file" 'Author checks need the batch stdin record'

expect "help still works after a flag" 0 "$BIN" --author-name='^Ada' --help
contains "help still works after a flag" 'require-signed'

if [ "$failures" -ne 0 ]; then
	echo "" >&2
	echo "$failures/$total CLI assertions failed" >&2
	exit 1
fi
echo "all $total CLI assertions passed"
