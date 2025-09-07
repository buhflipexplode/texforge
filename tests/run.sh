#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# Test driver.  Usage: sh tests/run.sh [TEST-FILE...]
#
#   TEXFORGE_BUILD   directory with the built programs (default: parent of
#                    this directory)
#   TEXFORGE_DIFF=1  also run the differential tests against the reference
#                    tools found in PATH (makeinfo, install-info).  Run these
#                    only inside the build container.

TESTS=$(cd "$(dirname "$0")" && pwd)
BUILD=${TEXFORGE_BUILD:-$(dirname "$TESTS")}
export TESTS BUILD

if [ ! -x "$BUILD/makeinfo" ] || [ ! -x "$BUILD/install-info" ]; then
	echo "run.sh: build makeinfo and install-info first (make)" >&2
	exit 2
fi

T=$(mktemp -d "${TMPDIR:-/tmp}/texforge-test.XXXXXX") || exit 2
trap 'rm -rf "$T"' EXIT HUP INT TERM
export T

# texi2any must behave exactly like makeinfo: test through a symlink.
mkdir "$T/bin"
cp "$BUILD/makeinfo" "$T/bin/makeinfo"
ln -s makeinfo "$T/bin/texi2any"
cp "$BUILD/install-info" "$T/bin/install-info"
MI=$T/bin/makeinfo
II=$T/bin/install-info
export MI II

if [ "${TEXFORGE_DIFF:-0}" = 1 ]; then
	REAL_MI=$(command -v makeinfo)
	REAL_II=$(command -v install-info)
	if [ -z "$REAL_MI" ] || [ -z "$REAL_II" ]; then
		echo "run.sh: TEXFORGE_DIFF=1 needs makeinfo and install-info in PATH" >&2
		exit 2
	fi
	export REAL_MI REAL_II
fi

if [ $# -eq 0 ]; then
	set -- "$TESTS"/t_*.sh
fi

failed=0
for t in "$@"; do
	name=$(basename "$t" .sh)
	case $name in
	t_diff_*)
		if [ "${TEXFORGE_DIFF:-0}" != 1 ]; then
			printf '# %s: skipped (set TEXFORGE_DIFF=1 in the container)\n' "$name"
			continue
		fi
		;;
	esac
	TESTNAME=$name sh "$t" || failed=$((failed + 1))
done

if [ "$failed" -ne 0 ]; then
	printf 'FAIL: %d test file(s) failed\n' "$failed"
	exit 1
fi
echo "PASS: all test files passed"
