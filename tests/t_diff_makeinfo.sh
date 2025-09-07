#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: output names and exit status against the reference
# makeinfo.  Run only inside the build container (TEXFORGE_DIFF=1).
. "$TESTS/lib.sh"

# run_one TOOL DIR ARGS: prints the files created, one line.
run_one() {
	fresh "$2"
	list_files >"$T/before"
	sh -c "$1 $3" >"$T/stdout_$2" 2>/dev/null
	echo "$?" >"$T/rc_$2"
	list_files | comm -13 "$T/before" - >"$T/files_$2"
}

n=0
while IFS='|' read -r desc flags files args; do
	case $desc in
	'#'* | '') continue ;;
	esac
	n=$((n + 1))
	run_one "$REAL_MI" "real$n" "$args"
	run_one "$MI" "ours$n" "$args"
	case $flags in
	*S*)
		# The reference writes one file per node; keep index.html only.
		grep -v '/.*\.html$' "$T/files_real$n" >"$T/f1"
		grep '/index\.html$' "$T/files_real$n" >>"$T/f1"
		sort -u "$T/f1" >"$T/files_real$n"
		;;
	esac
	so_real=0
	so_ours=0
	[ -s "$T/stdout_real$n" ] && so_real=1
	[ -s "$T/stdout_ours$n" ] && so_ours=1
	if cmp -s "$T/files_real$n" "$T/files_ours$n" &&
	    cmp -s "$T/rc_real$n" "$T/rc_ours$n" &&
	    [ "$so_real" = "$so_ours" ]; then
		pass "diff: $desc"
	else
		fail "diff: $desc" "real: $(tr '\n' ' ' <"$T/files_real$n") rc=$(cat "$T/rc_real$n")
ours: $(tr '\n' ' ' <"$T/files_ours$n") rc=$(cat "$T/rc_ours$n")"
	fi
done <"$TESTS/naming.tbl"

finish
