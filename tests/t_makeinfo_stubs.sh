#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Validity of the stub documents and of the Info preamble.
. "$TESTS/lib.sh"

fresh stubs
"$MI" doc.texi || fail "makeinfo doc.texi"

# --- Info ---------------------------------------------------------------
first=$(head -n 1 mydoc.info)
case $first in
"This is mydoc.info, produced by texforge "*) pass "info: preamble line" ;;
*) fail "info: preamble line" "$first" ;;
esac

if grep -q '^INFO-DIR-SECTION Software development$' mydoc.info &&
    grep -q '^START-INFO-DIR-ENTRY$' mydoc.info &&
    grep -q '^\* Sample: (mydoc)\.    A sample program\.$' mydoc.info &&
    grep -q '^END-INFO-DIR-ENTRY$' mydoc.info; then
	pass "info: dircategory and direntry copied"
else
	fail "info: dircategory and direntry copied"
fi

if grep -q "^File: mydoc.info,  Node: Top,  Up: (dir)\$" mydoc.info; then
	pass "info: node header"
else
	fail "info: node header"
fi

# Node separators: one before the node, one before the tag table, one
# before the end of the tag table, one before the local variables.
seps=$(od -An -c mydoc.info | tr -s ' ' '\n' | grep -c '^037$')
eq_text "info: four 0x1f separators" 4 "$seps"

# The tag table offset is the byte position of the 0x1f before the node.
off=$(sed -n 's/^Node: Top.\([0-9][0-9]*\)$/\1/p' mydoc.info)
byte=$(dd if=mydoc.info bs=1 skip="$off" count=1 2>/dev/null | od -An -c | tr -d ' ')
eq_text "info: tag table offset points at separator" "037" "$byte"

grep -q 'not converted' mydoc.info && pass "info: body says not converted" ||
	fail "info: body says not converted"

# install-info must accept it, and the entry must reach the dir file.
"$II" mydoc.info dir || fail "install-info on makeinfo output"
if grep -q '^\* Sample: (mydoc)\. *A sample program\.$' dir &&
    grep -q '^Software development$' dir; then
	pass "info: install-info installs the entry"
else
	fail "info: install-info installs the entry"
fi

# Two category/direntry pairs keep their pairing.
"$MI" dir2.texi
sec=$(grep -c '^INFO-DIR-SECTION ' two-entries.info)
eq_text "info: two sections written" 2 "$sec"
"$II" two-entries.info dir2
if sed -n '/^Category A$/,/^$/p' dir2 | grep -q 'Prog A' &&
    sed -n '/^Category B$/,$p' dir2 | grep -q 'Prog B'; then
	pass "info: entries land in their own sections"
else
	fail "info: entries land in their own sections"
fi

# A document without direntry still gives an installable file.
"$MI" nosf.texi
if [ "$(sed -n '1p' nosf.info)" != "" ] && grep -q "^File: nosf.info,  Node: Top" nosf.info; then
	pass "info: document without direntry"
else
	fail "info: document without direntry"
fi

# --- HTML ---------------------------------------------------------------
"$MI" --html --no-split doc.texi
h=mydoc.html
if head -n 1 "$h" | grep -q '^<!DOCTYPE html>$' && grep -q '</html>' "$h" &&
    grep -q '<title>Sample Manual</title>' "$h"; then
	pass "html: structure and title"
else
	fail "html: structure and title"
fi

"$MI" --html -o htmlout doc.texi
[ -f htmlout/index.html ] && pass "html: split output has index.html" ||
	fail "html: split output has index.html"

# --- plain text ----------------------------------------------------------
"$MI" --plaintext doc.texi >plain.out
if [ "$(sed -n 1p plain.out)" = "Sample Manual" ] &&
    [ "$(sed -n 2p plain.out)" = "*************" ]; then
	pass "plaintext: title and underline"
else
	fail "plaintext: title and underline" "$(head -3 plain.out)"
fi

# --- DocBook and Texinfo XML --------------------------------------------
"$MI" --docbook doc.texi
"$MI" --xml -o texinfo.xml doc.texi
head -n 1 mydoc.xml | grep -q '^<?xml version="1.0"' &&
	grep -q '<book' mydoc.xml && grep -q '</book>' mydoc.xml &&
	pass "docbook: structure" || fail "docbook: structure"
grep -q '<texinfo' texinfo.xml && grep -q '</texinfo>' texinfo.xml &&
	pass "xml: structure" || fail "xml: structure"

# Well-formedness, when a checker is available.
checker=
if command -v xmllint >/dev/null 2>&1; then
	checker="xmllint --noout --nonet"
elif command -v python3 >/dev/null 2>&1; then
	checker="python3 -c import\ sys,xml.dom.minidom;xml.dom.minidom.parse(sys.argv[1])"
fi
if [ -n "$checker" ]; then
	for f in mydoc.xml texinfo.xml; do
		# shellcheck disable=SC2086
		if $checker "$f" >/dev/null 2>&1; then
			pass "xml: $f is well-formed"
		else
			fail "xml: $f is well-formed"
		fi
	done
else
	echo "# no XML checker available; well-formedness not tested"
fi

# --- special characters in titles are escaped ----------------------------
cat >amp.texi <<'EOT'
\input texinfo
@setfilename amp.info
@settitle A & B <test> "quoted"
@node Top
@top T
@bye
EOT
"$MI" --html --no-split amp.texi
grep -q '<title>A &amp; B &lt;test&gt; &quot;quoted&quot;</title>' amp.html &&
	pass "html: title escaped" || fail "html: title escaped"

finish
