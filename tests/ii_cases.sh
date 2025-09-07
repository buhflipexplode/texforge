#!/bin/sh
# SPDX-License-Identifier: 0BSD
#
# install-info scenarios.  Sourced by t_install_info.sh and
# t_diff_install_info.sh; each c_NAME function runs in an empty directory
# and leaves its result in the file "dir".  $II names the program to run.

# mk_info NAME SECTION ENTRY...: writes NAME.info with one direntry block.
# An empty SECTION omits the INFO-DIR-SECTION line.
mk_info() {
	_n=$1
	_s=$2
	shift 2
	{
		printf 'This is %s.info, a test file.\n\n' "$_n"
		[ -n "$_s" ] && printf 'INFO-DIR-SECTION %s\n' "$_s"
		printf 'START-INFO-DIR-ENTRY\n'
		for _e in "$@"; do
			printf '%s\n' "$_e"
		done
		printf 'END-INFO-DIR-ENTRY\n\n\037\nFile: %s.info,  Node: Top,  Up: (dir)\n\nBody.\n\n' "$_n"
	} >"$_n.info"
}

# mk_dir [PRINTF-ARGS]: header, menu line, then the given body text.
mk_dir() {
	printf 'Test directory header.\n\037\nFile: dir,\tNode: Top\tTest\n\n* Menu:\n\n' >dir
	[ $# -gt 0 ] && printf "$@" >>dir
	return 0
}

BASE3='Basics\n* Bas: (bas).  B.\n* Mid: (mid).  M.\n* Zap: (zap).  Z.\n\nOther\n* Ot: (ot).  O.\n'

c_create_new() {
	mk_info foo "Software development" "* Foo: (foo).           The foo program."
	$II foo.info dir
}
c_add_second() {
	mk_info foo "Software development" "* Foo: (foo).  The foo program."
	mk_info bar "Software development" "* Bar: (bar).  The bar program."
	$II foo.info dir; $II bar.info dir
}
c_add_twice() {
	mk_info foo "Basics" "* Foo: (foo).  The foo program."
	$II foo.info dir; $II foo.info dir
}
c_replace_same_name() {
	mk_dir 'Basics\n* Mid: (mid).  M.\n'
	mk_info x Basics "* Mid: (x).  new."
	$II x.info dir
}
c_new_sections_sorted() {
	mk_info alpha "Software development" "* Alpha: (alpha).  A."
	mk_info beta "Basics" "* Beta: (beta).  B."
	mk_info zeta "Zebra stuff" "* Zeta: (zeta).  Z."
	mk_info nosec "" "* Nosec: (nosec).  No section."
	for f in alpha beta zeta nosec; do $II $f.info dir; done
}
c_sections_in_unsorted_dir() {
	mk_dir 'Zoo\n* Zed: (zed).  Z.\n* Aaa: (aaa).  A.\n\nApples\n* Pear: (pear).  P.\n* Fig: (fig).  F.\n\nmiddle\n* Mid: (mid).  M.\n\nBasics\n* Bas: (bas).  B.\n'
	mk_info e1 "Apples" "* Mango: (e1).  M."
	mk_info e2 "Zoo" "* Mm: (e2).  M."
	mk_info e3 "Newsec" "* N: (e3).  N."
	mk_info e4 "apples" "* lower: (e4).  l."
	mk_info e6 "Software development" "* Prog: (e6).  p."
	mk_info e7 "Zzz" "* Prog7: (e7).  p."
	mk_info e8 "AAA first" "* Prog8: (e8).  p."
	for f in e1 e2 e3 e4 e6 e7 e8; do $II $f.info dir; done
}
c_entry_sorted_insert() {
	mk_dir "$BASE3"
	mk_info a Basics "* Nn: (a).  x."
	mk_info b Basics "* Aaa: (b).  x."
	mk_info c Basics "* Zzz: (c).  x."
	mk_info d Basics "* mid2: (d).  x."
	for f in a b c d; do $II $f.info dir; done
}
c_entries_one_file_sorted() {
	mk_dir 'S\n* Bb: (bb).  B.\n* Bd: (bd).  D.\n\nT\n* Tt: (tt).  T\n'
	mk_info x S "* Bc: (x).  dd" "* Ba: (x).  dd"
	$II x.info dir
}
c_entries_one_file_beyond_end() {
	mk_dir 'S\n* Bb: (bb).  B.\n* Bd: (bd).  D.\n\nT\n* Tt: (tt).  T\n'
	mk_info x S "* Be: (x).  dd" "* Bc: (x).  dd" "* Ba: (x).  dd"
	$II x.info dir
}
c_entries_one_file_mixed() {
	mk_dir 'S\n* Bb: (bb).  B.\n* Bd: (bd).  D.\n'
	mk_info x S "* Bc: (x).  dd" "* Be: (x).  dd" "* Ba: (x).  dd"
	$II x.info dir
}
c_entries_single_existing() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n'
	mk_info x Basics "* Cc: (x).  dd" "* Bz: (x).  dd" "* Aa: (x).  dd"
	$II x.info dir
}
c_remove_basic() {
	mk_info y Basics "* Yy: (y).  yy."
	mk_info z Basics "* Zz: (z).  zz."
	$II y.info dir; $II z.info dir; $II --remove y.info dir
}
c_remove_last_entry_drops_section() {
	mk_info y Basics "* Yy: (y).  yy."
	mk_info z Other "* Zz: (z).  zz."
	$II y.info dir; $II z.info dir; $II --delete z.info dir
}
c_remove_middle_section() {
	mk_dir 'A\n* Q: (q).  q\n\nBasics\n* Third: (y).  t\n\nC\n* R: (r).  r\n'
	mk_info y Basics "* Third: (y).  t"
	$II --remove y.info dir
}
c_remove_by_target() {
	mk_dir 'Basics\n* Other: (y).  o\n* Yname: (zzz).  nm\n* Third: (y.info)Node.  t\n* Fourth: (y.info.gz).  t\n* Fifth: (y.gz).  t\n* Keep: (yy).  k\n* Keep2: (xy).  k\n'
	mk_info y Basics "* Yname: (y).  y"
	$II --remove y.info dir
}
c_remove_exactly() {
	mk_dir 'Basics\n* Third: (y.info)Node.  t\n* Fourth: (y).  t\n'
	mk_info y Basics "* Yname: (y).  y"
	$II --remove-exactly y.info dir
}
c_remove_multiline() {
	mk_dir 'Basics\n* Third: (y).  line one\n                  continues here\n* Keep: (k).  keep\n'
	mk_info y Basics "* Yname: (y).  y"
	$II --remove y.info dir
}
c_remove_keep_old() {
	mk_info y Basics "* Yy: (y).  yy."
	$II y.info dir; $II --delete --keep-old y.info dir
}
c_keep_old_duplicate() {
	mk_dir 'Basics\n* Mid: (mid).  M.\n\nOther\n* Zed: (zed).  Z.\n'
	mk_info x Basics "* Mid: (x).  new."
	$II --keep-old x.info dir
}
c_dup_name_other_section() {
	mk_dir 'Basics\n* Mid: (mid).  M.\n\nOther\n* Zed: (zed).  Z.\n'
	mk_info x Other "* Mid: (x).  new."
	$II x.info dir
}
c_entry_option() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --entry="* Custom: (y).  Custom desc." --section Basics y.info dir
}
c_entry_twice() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --entry="* C2: (y).  d2." --entry="* C1: (y).  d1." --section Basics y.info dir
}
c_entry_multiline() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --entry="* C1: (y).  d1
   more text here." --section Basics y.info dir
}
c_name_description() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --name="Nm" --description="desc d" --section Basics y.info dir
}
c_item_menuentry() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --item="* It: (y).  item." --section Basics y.info dir
}
c_section_option() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --section=Chosen y.info dir
}
c_section_twice() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --section=Basics --section=Other y.info dir
}
c_section_regex_form() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --section Ot Other y.info dir
}
c_section_regex_first_match() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --section Basics Other y.info dir
}
c_section_regex_no_match() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --section zzz Newsec y.info dir
}
c_regex_plus_section() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --regex='^Oth' --section=Basics y.info dir
}
c_regex_replaces_file_sections() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --regex='Oth' y.info dir
}
c_regex_no_match_uses_file() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --regex='zzz' y.info dir
}
c_add_once() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\nOther\n* R: (r).  r\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --add-once --section=Basics --section=Other y.info dir
}
c_defsection() {
	mk_info ns "" "* NS: (ns).  ns."
	$II --defsection=Defsec ns.info dir
}
c_default_misc() {
	mk_info ns "" "* NS: (ns).  ns."
	$II ns.info dir
}
c_two_sections_two_blocks() {
	printf 'This is m.info\n\nINFO-DIR-SECTION Sec One\nSTART-INFO-DIR-ENTRY\n* M1: (m).  one.\nEND-INFO-DIR-ENTRY\n\nINFO-DIR-SECTION Sec Two\nSTART-INFO-DIR-ENTRY\n* M2: (m).  two.\nEND-INFO-DIR-ENTRY\n\n\037\nFile: m.info,  Node: Top\n\nX\n' >m.info
	$II m.info dir
}
c_two_sections_one_block() {
	printf 'This is m.info\n\nINFO-DIR-SECTION Sec One\nINFO-DIR-SECTION Sec Two\nSTART-INFO-DIR-ENTRY\n* M1: (m).  one.\nEND-INFO-DIR-ENTRY\n\n\037\nFile: m.info,  Node: Top\n\nX\n' >m.info
	$II m.info dir
}
c_two_blocks_one_section() {
	printf 'This is m.info\n\nINFO-DIR-SECTION Sec One\nSTART-INFO-DIR-ENTRY\n* M1: (m).  one.\nEND-INFO-DIR-ENTRY\nSTART-INFO-DIR-ENTRY\n* M2: (m).  two.\nEND-INFO-DIR-ENTRY\n\n\037\nFile: m.info,  Node: Top\n\nX\n' >m.info
	$II m.info dir
}
c_long_description() {
	mk_info y Basics "* Yy: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night falls and then some more words follow here."
	$II y.info dir
}
c_long_name() {
	mk_info y Basics "* A rather long entry name here: (y).  Desc that is long enough to wrap around the line limit of the file."
	$II y.info dir
}
c_name_length_boundary() {
	mk_info y Basics "* abcdefghijklm: (xxxxxxxx).  D." "* abcdefghijklmn: (xxxxxxxxx).  D." "* abcdefghijklmno: (xxxxxxxxx).  D."
	$II y.info dir
}
c_calign() {
	mk_info y Basics "* N: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night falls and then some more words follow here."
	$II --calign=40 y.info dir
}
c_align() {
	mk_info y Basics "* N: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night falls and then some more words follow here."
	$II --align=40 y.info dir
}
c_align_calign() {
	mk_info y Basics "* N: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night falls and then some more words follow here."
	$II --align=20 --calign=24 y.info dir
}
c_calign_small() {
	mk_info y Basics "* N: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night."
	$II --calign=10 y.info dir
}
c_max_width() {
	mk_info y Basics "* N: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night."
	$II --max-width=50 y.info dir
}
c_maxwidth_spelling() {
	mk_info y Basics "* N: (y).  The quick brown fox jumps over the lazy dog and keeps running through the forest until night."
	$II --maxwidth=50 y.info dir
}
c_no_indent() {
	mk_info y Basics "* N: (y).  Desc one" "                two"
	$II --no-indent y.info dir
}
c_multiline_joined() {
	mk_info y Basics "* N: (y).  first line" "                     second line." "                     third."
	$II y.info dir
}
c_entry_forms() {
	mk_info y Basics "* A: (y)Node. Desc a." "* B: (y).	Desc b." "* C: (y)." "* D::  Menu style."
	$II y.info dir
}
c_info_dir_option() {
	mk_info y Basics "* Yy: (y).  yy."
	mkdir idir
	$II --info-dir=idir y.info
	cp idir/dir dir
}
c_dir_file_info_file() {
	mk_info y Basics "* Yy: (y).  yy."
	$II --dir-file=dir --info-file=y.info
}
c_test_mode() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II --test y.info dir >/dev/null
}
c_gzip() {
	mk_info g Basics "* Gg: (g).  gz."
	gzip g.info
	$II g.info.gz dir
}
c_gzip_by_plain_name() {
	mk_info g Basics "* Gg: (g).  gz."
	gzip g.info
	$II g.info dir
}
c_no_trailing_newline() {
	mk_dir 'A\n* Q: (q).  q'
	mk_info y Basics "* Yy: (y).  yy."
	$II y.info dir
}
c_tail_preserved() {
	mk_dir 'A\n* Q: (q).  q\n\037\nTag Table:\nEnd Tag Table\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II y.info dir
}
c_trailing_blank_line() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II y.info dir
}
c_trailing_blank_new_section() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n\n'
	mk_info y Zzz "* Yy: (y).  yy."
	$II y.info dir
}
c_entry_before_section() {
	mk_dir '* Pre: (pre).  p\n\nBasics\n* Q: (q).  q\n'
	mk_info y Basics "* Yy: (y).  yy."
	$II y.info dir
}
c_no_entries_in_info() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n'
	printf 'This is nd.info\n\n\037\nFile: nd.info,  Node: Top\n\nX\n' >nd.info
	$II nd.info dir 2>/dev/null
}
c_menu_style_sorting() {
	mk_dir 'Basics\n* Bas: (bas).  B.\n* Zap::\n'
	mk_info y Basics "* Mid: (y).  m."
	$II y.info dir
}

# Names of all scenarios, in file order.
ii_case_names() {
	sed -n 's/^c_\([a-z0-9_]*\)() {$/\1/p' "$TESTS/ii_cases.sh"
}
