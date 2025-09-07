#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Shared helpers for the texforge test scripts.  Sourced, never run.
#
# Environment (set by run.sh):
#   TESTS       absolute path of the tests directory
#   BUILD       directory holding the built makeinfo and install-info
#   T           scratch directory for this run
#   MI, II      paths of the programs under test
#   REAL_MI, REAL_II   reference tools; set only when TEXFORGE_DIFF=1

NPASS=0
NFAIL=0

pass() {
	NPASS=$((NPASS + 1))
	printf 'ok - %s\n' "$1"
}

fail() {
	NFAIL=$((NFAIL + 1))
	printf 'not ok - %s\n' "$1"
	if [ -n "${2:-}" ]; then
		printf '%s\n' "$2" | sed 's/^/    /'
	fi
}

finish() {
	printf '# %s: %d passed, %d failed\n' "$TESTNAME" "$NPASS" "$NFAIL"
	[ "$NFAIL" -eq 0 ]
}

# fresh DIR: empty scratch directory populated with the fixtures; cd into it.
fresh() {
	rm -rf "$T/$1"
	mkdir -p "$T/$1"
	cp -R "$TESTS/data/." "$T/$1/"
	cd "$T/$1" || exit 1
}

# list_files: regular files below the current directory, sorted.
list_files() {
	find . -type f | sed 's|^\./||' | sort
}

# eq_text DESC EXPECTED ACTUAL
eq_text() {
	if [ "$2" = "$3" ]; then
		pass "$1"
	else
		fail "$1" "expected: $2
actual:   $3"
	fi
}

# eq_file DESC EXPECTED-FILE ACTUAL-FILE
eq_file() {
	if cmp -s "$2" "$3"; then
		pass "$1"
	else
		fail "$1" "$(diff "$2" "$3" | head -20)"
	fi
}
