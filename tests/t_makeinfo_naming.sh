#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Output file naming of makeinfo, checked against recorded expectations.
. "$TESTS/lib.sh"

n=0
while IFS='|' read -r desc flags files args; do
	case $desc in
	'#'* | '') continue ;;
	esac
	n=$((n + 1))
	fresh "naming$n"
	list_files >"$T/before"
	# shellcheck disable=SC2086
	sh -c "$MI $args" >"$T/stdout" 2>"$T/stderr"
	rc=$?
	list_files | comm -13 "$T/before" - | tr '\n' ' ' | sed 's/ $//' >"$T/got"
	got=$(cat "$T/got")
	if [ "$rc" -ne 0 ]; then
		fail "$desc" "exit status $rc: $(head -3 "$T/stderr")"
		continue
	fi
	eq_text "$desc: files" "$files" "$got"
	case $flags in
	*O*)
		if [ -s "$T/stdout" ]; then
			pass "$desc: stdout"
		else
			fail "$desc: stdout expected"
		fi
		;;
	*)
		if [ -s "$T/stdout" ]; then
			fail "$desc: stdout should be empty"
		fi
		;;
	esac
done <"$TESTS/naming.tbl"

finish
