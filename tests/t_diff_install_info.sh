#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Differential test: dir contents and exit status against the reference
# install-info.  Run only inside the build container (TEXFORGE_DIFF=1).  The
# header prose of a newly created dir file differs by design, so only the
# text from the "* Menu:" line on is compared.
. "$TESTS/lib.sh"
. "$TESTS/ii_cases.sh"

for name in $(ii_case_names); do
	for who in real ours; do
		fresh "d_${who}_$name"
		if [ $who = real ]; then II=$REAL_II; else II=$T/bin/install-info; fi
		( "c_$name" ) >/dev/null 2>&1
		echo $? >rc
		sed -n '/^\* Menu:/,$p' dir >got.menu 2>/dev/null
	done
	r=$T/d_real_$name
	o=$T/d_ours_$name
	if cmp -s "$r/got.menu" "$o/got.menu" && cmp -s "$r/rc" "$o/rc"; then
		pass "diff: $name"
	else
		fail "diff: $name" "$(diff "$r/got.menu" "$o/got.menu" | head -12)"
	fi
done

finish
