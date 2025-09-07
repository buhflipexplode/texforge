#!/bin/sh
# SPDX-License-Identifier: 0BSD
# install-info scenarios against recorded results.  The header of a dir
# file is not compared; only the text from the "* Menu:" line on is.
. "$TESTS/lib.sh"
. "$TESTS/ii_cases.sh"

for name in $(ii_case_names); do
	fresh "ii_$name"
	( "c_$name" ) >/dev/null 2>&1
	rc=$?
	if [ ! -f dir ]; then
		fail "$name" "no dir file produced (status $rc)"
		continue
	fi
	sed -n '/^\* Menu:/,$p' dir >got.menu
	if [ ! -f "$TESTS/expected/$name.menu" ]; then
		fail "$name" "missing tests/expected/$name.menu"
		continue
	fi
	eq_file "$name" "$TESTS/expected/$name.menu" got.menu
done

# --- options and errors --------------------------------------------------
fresh ii_misc
mk_info y Basics "* Yy: (y).  yy."

"$II" --version >v.out
head -n 1 v.out | grep -q '^install-info (texforge .*, texinfo-compatible) [0-9][0-9]*\.[0-9]' &&
	pass "version line" || fail "version line" "$(head -1 v.out)"
grep -qi 'GNU' v.out && fail "version must not claim GNU" || pass "version does not claim GNU"
"$II" --help | head -n 1 | grep -q '^Usage: install-info' && pass "help usage line" || fail "help usage line"

"$II" >/dev/null 2>&1
eq_text "no arguments: status" 1 "$?"
"$II" y.info >/dev/null 2>&1
eq_text "no dir file: status" 1 "$?"
"$II" --bogus y.info dir >/dev/null 2>&1
eq_text "unknown option: status" 1 "$?"
"$II" nonexistent.info dir >/dev/null 2>&1
eq_text "missing info file: status" 1 "$?"
[ ! -f dir ] && pass "missing info file: dir untouched" || fail "missing info file: dir untouched"
printf 'plain text\n' >notinfo
"$II" notinfo dir >/dev/null 2>&1
eq_text "file without node separator: status" 1 "$?"
"$II" y.info /proc/texforge-none/dir >/dev/null 2>&1
eq_text "unwritable dir: status" 1 "$?"

# --test must not create or change anything.
"$II" --test y.info dir >/dev/null 2>&1
[ ! -f dir ] && pass "--test does not create the dir file" || fail "--test does not create the dir file"

# Creation: the new file starts with a header that ends in the menu line.
"$II" y.info dir
sed -n '/^\* Menu:/q;p' dir | grep -q "File: dir,	Node: Top" && pass "created dir has a Top node header" ||
	fail "created dir has a Top node header"
sed -n '/^\* Menu:/,$p' dir | head -n 2 | tail -n 1 | grep -q '^$' && pass "menu line followed by blank" || fail "menu line followed by blank"

# Removing from a missing dir file is only a warning.
rm -f dir
"$II" --remove y.info dir >/dev/null 2>&1
eq_text "--remove with no dir file: status" 0 "$?"
[ ! -f dir ] && pass "--remove does not create the dir file" || fail "--remove does not create the dir file"

# Entries of a second manual must survive a remove of the first.
"$II" y.info dir
mk_info z Basics "* Zz: (z).  zz."
"$II" z.info dir
"$II" --remove y.info dir
grep -q '^\* Zz:' dir && ! grep -q '^\* Yy:' dir && pass "remove keeps other manuals" || fail "remove keeps other manuals"

finish
