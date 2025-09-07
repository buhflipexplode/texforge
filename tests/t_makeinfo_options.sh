#!/bin/sh
# SPDX-License-Identifier: 0BSD
# Command line behaviour of makeinfo / texi2any.
. "$TESTS/lib.sh"

fresh opts

# --version: first line shape, same through both names, status 0.
"$MI" --version >v1.out 2>&1
rc=$?
"$(dirname "$MI")/texi2any" --version >v2.out 2>&1
eq_text "version: status" 0 "$rc"
if cmp -s v1.out v2.out; then pass "version: identical under both names"; else fail "version: identical under both names"; fi
l1=$(head -n 1 v1.out)
case $l1 in
"texi2any (texforge "*", texinfo-compatible) "[0-9]*.[0-9]*) pass "version: first line form ($l1)" ;;
*) fail "version: first line form" "$l1" ;;
esac
if grep -qi 'GNU' v1.out; then fail "version: must not claim to be GNU"; else pass "version: does not claim to be GNU"; fi
eq_text "version: stderr empty" 0 "$("$MI" --version 2>&1 >/dev/null | wc -c | tr -d ' ')"

# The probe used by common version checks: a minimum version comparison.
major=$(sed -n '1s/.*) \([0-9][0-9]*\)\..*/\1/p' v1.out)
if [ "${major:-0}" -ge 5 ]; then pass "version: major >= 5"; else fail "version: major >= 5" "$major"; fi

# --help
"$MI" --help >h.out
rc=$?
eq_text "help: status" 0 "$rc"
head -n 1 h.out | grep -q '^Usage: makeinfo' && pass "help: usage line" || fail "help: usage line"

# Behaviour is independent of the program name.
"$(dirname "$MI")/texi2any" doc.texi && [ -f mydoc.info ] &&
	pass "texi2any produces output" || fail "texi2any produces output"
rm -f mydoc.info

# Unknown and unsupported options never fail.
"$MI" --totally-unknown --also-unknown=3 -Z doc.texi >/dev/null 2>&1
eq_text "unknown options: status" 0 "$?"
[ -f mydoc.info ] && pass "unknown options: output written" || fail "unknown options: output written"
rm -f mydoc.info

# Option abbreviations.
"$MI" --no-sp --out=ab.info doc.texi >/dev/null 2>&1
[ -f ab.info ] && pass "abbreviated long options" || fail "abbreviated long options"

# Unsupported output formats: success, nothing written, warning.
"$MI" --pdf doc.texi >/dev/null 2>pdf.err
eq_text "--pdf: status" 0 "$?"
grep -q 'not supported' pdf.err && pass "--pdf: warning" || fail "--pdf: warning"
[ ! -f mydoc.pdf ] && [ ! -f mydoc.info ] && pass "--pdf: no output" || fail "--pdf: no output"

# --no-warn silences warnings.
"$MI" --no-warn --pdf doc.texi >/dev/null 2>quiet.err
[ ! -s quiet.err ] && pass "--no-warn silences warnings" || fail "--no-warn silences warnings"

# Errors: unreadable input is a failure, other inputs are still converted.
"$MI" nonexistent.texi doc.texi >/dev/null 2>err.out
rc=$?
eq_text "missing input: status" 1 "$rc"
[ -f mydoc.info ] && pass "missing input: later inputs still converted" || fail "missing input: later inputs still converted"
grep -q 'nonexistent.texi' err.out && pass "missing input: names the file" || fail "missing input: names the file"
rm -f mydoc.info

# Unwritable output is a failure.
"$MI" -o /proc/texforge-nonexistent/x.info doc.texi >/dev/null 2>&1
eq_text "unwritable output: status" 1 "$?"
printf 'x' >notadir
"$MI" -o notadir/x.info doc.texi >/dev/null 2>&1
eq_text "output below a regular file: status" 1 "$?"

# Constructs the stub does not understand are not errors.
cat >odd.texi <<'EOT'
\input texinfo
@setfilename odd.info
@settitle Odd @code{construct} @unknowncmd{x}
@node Top
@top Odd
@unknownblock
@weirdcommand a b c
@end unknownblock
@include missing-file.texi
@bye
EOT
"$MI" odd.texi >/dev/null 2>&1
eq_text "unknown constructs and missing @include: status" 0 "$?"
[ -f odd.info ] && pass "unknown constructs: output written" || fail "unknown constructs: output written"
grep -q '^Odd construct' odd.info && pass "title markup flattened" || fail "title markup flattened" "$(grep -n Odd odd.info | head -3)"

# @include honours -I and -P; the search path order is -P first.
mkdir inc2
printf 'from inc2\n' >inc2/part.texi
"$MI" -P inc2 -I incdir --macro-expand=expanded.txt inc.texi >/dev/null 2>&1
grep -q 'from inc2' expanded.txt && pass "-P directory searched first" || fail "-P directory searched first"
"$MI" -I inc2 -I incdir --macro-expand=expanded.txt inc.texi >/dev/null 2>&1
grep -q 'from inc2' expanded.txt && pass "-I directories in order" || fail "-I directories in order"
"$MI" --macro-expand=expanded.txt inc.texi >/dev/null 2>&1
eq_text "missing include is only a warning" 0 "$?"

# stdin as input.
printf '\\input texinfo\n@settitle Stdin\n@node Top\n@top T\n@bye\n' | "$MI" - >/dev/null 2>&1
[ -f stdin.info ] && pass "standard input as '-'" || fail "standard input as '-'"

# Conditional text: @ifset with -D, @iftex ignored, @ignore skipped.
rm -f main.info alt.info
"$MI" cond.texi
grep -q 'INFO-DIR-SECTION Info only' main.info &&
	! grep -q 'TeX only' main.info && ! grep -q ignored main.info &&
	pass "conditionals: @ifinfo yes, @iftex and @ignore no" ||
	fail "conditionals: @ifinfo yes, @iftex and @ignore no"
"$MI" --iftex --no-ifinfo cond.texi
grep -q 'INFO-DIR-SECTION TeX only' main.info && ! grep -q 'Info only' main.info &&
	pass "conditionals: --iftex --no-ifinfo" || fail "conditionals: --iftex --no-ifinfo"

# Overwrite warning for repeated output names.
"$MI" doc.texi doc.texi >/dev/null 2>ow.err
grep -q 'overwriting file: mydoc.info' ow.err && pass "overwriting file warning" || fail "overwriting file warning"

finish
