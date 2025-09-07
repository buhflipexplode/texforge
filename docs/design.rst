.. SPDX-License-Identifier: 0BSD

=====================
texforge design notes
=====================

Scope
=====

Stage 1 provides two programs written in C99 with POSIX.1-2008 interfaces
only:

``makeinfo`` (also installed as ``texi2any``)
    A stand-in for the Texinfo converter. It accepts the command lines that
    build systems pass, reads each input file, and writes a minimal valid
    stub in the requested format under the file name a build expects. It
    never translates Texinfo text.

``install-info``
    A working implementation of the Info directory maintenance tool.

``texi2dvi`` and ``texi2pdf`` are out of scope.

References used
===============

The implementation is clean-room. The sources consulted are:

* the observable behaviour of the Texinfo tools shipped in the
  ``curve/base:phase0`` image, run as black boxes on test documents and
  ``dir`` files written for this project;
* the Info file format as it appears in output that texforge itself
  generates;
* POSIX.1-2008 (``regex.h``, ``popen``, ``mkdir``, make inference rules).

No Texinfo source code, test file, or configure script was read. The text of
the reference tools' help and version output and of the header prose of a
``dir`` file is not reproduced; texforge uses its own wording and keeps only
the structural elements (node separator, ``File:`` line, ``* Menu:`` line).

Architecture
============

::

    src/util.[ch]       memory, buffers, string lists, paths, messages
    src/version.h       release and compatibility version constants
    src/texi.[ch]       Texinfo reader: lexer and document scanner
    src/backend.[ch]    backend registry, shared stub wording
    src/back_info.c     Info stub
    src/back_text.c     plain text stub
    src/back_html.c     HTML stub
    src/back_xml.c      DocBook and Texinfo XML stubs
    src/outname.[ch]    output file naming
    src/makeinfo.c      command line driver
    src/dirfile.[ch]    model of an Info dir file and its edits
    src/install-info.c  command line driver and Info file reader

Reader and backends
-------------------

The reader is independent of every backend. Its lexer
(``texi_lex_line``, ``texi_flatten``) splits a line that starts with an
``@`` command into name and arguments and flattens inline markup in short
arguments. The scanner (``texi_read``) walks a file, expands ``@include``
through the ``-P``/``-I`` search path, evaluates ``@ifset``, ``@ifclear``,
the ``@if<format>`` family, ``@ignore`` and raw blocks, applies ``-D`` and
``-U``, and records ``@setfilename``, ``@settitle``, ``@top``, ``@node``
names and the ``@dircategory``/``@direntry`` blocks in a ``struct
texi_doc``.

A backend is a function ``int emit(FILE *, const struct texi_doc *, const
struct emit_args *)`` registered in ``backend.c``. Stage 1 backends write
stubs. A converter replaces the scanner by a parser that builds a tree on
the same lexer, and replaces the body of each emit function; the driver,
the naming rules and install-info are unaffected.

The driver (``makeinfo.c``) parses options, calls the scanner, asks
``outname.c`` where the output goes, creates parent directories, opens the
file and calls the backend.

Stub contents
-------------

Info
    A preamble line, the ``INFO-DIR-SECTION`` and
    ``START-INFO-DIR-ENTRY`` blocks of the input (each category line
    followed by the entry block it precedes), a 0x1F separator, a
    ``File: NAME,  Node: Top,  Up: (dir)`` header, the title underlined with
    asterisks, a sentence stating that the document was not converted, a tag
    table whose offset is the position of the separator, and the coding
    trailer. ``install-info`` accepts the result.

Plain text
    The title, an asterisk underline, and the same sentence. ``--no-headers``
    Info output uses it.

HTML
    A complete HTML5 page with escaped title.

DocBook
    DocBook XML 4.5 with a ``book`` holding one ``chapter``.

Texinfo XML
    A ``texinfo`` element with title and a ``top`` element; no DTD
    reference.

Info output is never split into ``NAME.info-N`` parts. Stub files are far
below the size at which the reference converter splits (its default split
size is 300000 bytes), so the name set agrees for every document whose real
output is small. A converter that produces large output will need to add the
splitting logic to the Info backend.

Command line compatibility: makeinfo
====================================

Short options may be clustered and may carry their value attached
(``-ofile``). Long options accept ``--name=value`` or ``--name value`` and
any unambiguous prefix. Unknown options are ignored. ``--`` ends options and
``-`` names standard input.

.. list-table::
   :header-rows: 1
   :widths: 30 14 56

   * - Option
     - Status
     - Notes
   * - ``-o``, ``--output``
     - handled
     - See `Output naming`_.
   * - ``--no-split``
     - handled
     - Single HTML file.
   * - ``--split=TYPE``
     - handled
     - Selects split mode for HTML (already the default). Ignored for Info,
       where the reference converter also ignores it with a warning.
   * - ``-I DIR``, ``-P DIR``
     - handled
     - ``@include`` search path. ``-P`` entries come first, the last one
       given first of all.
   * - ``--html``, ``--plaintext``, ``--docbook``, ``--xml``, ``--info``
     - handled
     - Select the backend. The last one wins.
   * - ``--pdf``, ``--dvi``, ``--ps``, ``--dvipdf``, ``--epub3``, ``--latex``
     - accepted
     - Warning, nothing written, status 0.
   * - ``--no-headers``
     - handled
     - Info becomes plain text and defaults to standard output.
   * - ``-D VAR``, ``-U VAR``
     - handled
     - Conditionals (``@ifset``, ``@ifclear``). ``-D 'VAR VAL'`` is
       accepted.
   * - ``--ifFORMAT``, ``--no-ifFORMAT``
     - handled
     - Force format conditionals on or off.
   * - ``-E``, ``--macro-expand``
     - handled
     - Writes the source with ``@include`` expanded (macros are not
       expanded); the normal output is written as well. Applies to the
       first input only.
   * - ``--internal-links``
     - handled
     - Writes one ``index.html<TAB>toc<TAB>Top`` line for split HTML.
   * - ``--no-warn``
     - handled
     - Suppresses warnings.
   * - ``-v``, ``--verbose``
     - handled
     - Names each file written, on standard error.
   * - ``--version``, ``--help``
     - handled
     - See `Version string`_.
   * - ``-F``, ``--force``, ``--no-validate``
     - ignored
     -
   * - ``-c``, ``--set-customization-variable``
     - ignored
     - Customization variables that change the output (for example
       ``SPLIT`` and ``NODE_FILES``) have no effect.
   * - ``--css-include``, ``--css-ref``
     - ignored
     - The reference converter only warns when a ``--css-include`` file is
       missing.
   * - ``--number-sections``, ``--no-number-sections``
     - ignored
     -
   * - ``--fill-column``, ``--paragraph-indent``, ``--footnote-style``,
       ``--split-size``
     - ignored
     -
   * - ``--enable-encoding``, ``--disable-encoding``
     - ignored
     -
   * - ``--error-limit``, ``--trace-includes``, ``--node-files``,
       ``--transliterate-file-names``, ``--document-language``,
       ``--conf-dir``, ``--init-file``, ``--Xopt``
     - ignored
     -
   * - any unknown option
     - ignored
     - The reference converter rejects unknown options with status 1;
       texforge never fails on them.
   * - multiple input files
     - handled
     - Each is converted; an unreadable one sets status 1 and the rest
       continue.

Exit status
-----------

0 on success, including for constructs the scanner does not understand and
for a missing ``@include`` file (a warning; the reference converter exits
1 for the latter). 1 for an unreadable input file, an output file or
directory that cannot be created or written, or a write error on standard
output.

With no input file, standard input is read unless it is a terminal, in
which case the program reports a missing file argument and exits 1. Output
for standard input is named ``stdin.info`` and so on.

Output naming
=============

The rules were derived by running the reference converter on test documents
in the build container and recording the files it creates. The reference
used is the Texinfo release 7.2 present in the phase0 image. Let *sf* be the
``@setfilename`` value (a path relative to the current directory) and *base*
the input file name without directory and without its last extension.

``--info`` (default)
    Output is *sf* if present, else *base*\ ``.info`` in the current
    directory. The directory part of *sf* is honoured and created.

``--html`` (split)
    Output is the directory *stem*\ ``_html`` in the current directory,
    where *stem* is *sf* without directory and extension, or *base*. The
    stub writes ``index.html`` in it; the reference converter also writes
    one file per node. Other releases may name the directory differently;
    the 7.2 behaviour is what is implemented.

``--html --no-split``
    Output is *sf* with its extension replaced by ``.html`` (directory part
    kept), else *base*\ ``.html``.

``--docbook``, ``--xml``
    Output is *sf* with its extension replaced by ``.xml`` (directory part
    kept), else *base*\ ``.xml``.

``--plaintext``
    Output goes to standard output. ``--no-headers`` for Info behaves the
    same way.

``-o DEST``
    ``-o -`` writes to standard output in every format. DEST is a
    *directory target* if it ends in ``/`` or already is a directory. Then:

    * for non-split formats the file is created inside it under the
      basename of its default name (plain text uses *stem*\ ``.txt``), for
      every input file;
    * for split HTML DEST itself is the output directory, for every input
      file (later inputs overwrite ``index.html`` and the converter warns).

    Otherwise DEST is the output file, or for split HTML the output
    directory (even when it is called ``foo.html``), and it applies to the
    first input file only; the remaining inputs use default names (or
    standard output for plain text). Parent directories of the output are
    created. Whether DEST is a directory is decided once, before any output
    is written.

Two inputs that produce the same file name give an ``overwriting file``
warning.

Version string
==============

``makeinfo --version`` and ``install-info --version`` print as their first
line::

    texi2any (texforge 0.1.0, texinfo-compatible) 7.2
    install-info (texforge 0.1.0, texinfo-compatible) 7.2

Both programs exit 0 and print the same first line shape under both
``makeinfo`` and ``texi2any`` names, as the reference converter does. The
second number is the compile-time constant ``TEXFORGE_COMPAT_VERSION``
(default ``7.2``) in ``src/version.h``. The text does not say that the
program is GNU Texinfo.

Evidence
--------

Configure scripts and Makefiles were run unmodified in the build container
against a fake ``makeinfo`` whose first output line was varied; the scripts
themselves were not read.

* Permissively licensed packages with Autotools build systems (flex 2.6.4,
  libffi 3.5.2, file 5.46, ncurses 6.5, xz 5.8.1, pkgconf 2.5.1, expat
  2.7.1, zlib 1.3.1, bc 7.0.3): ``configure`` never runs ``makeinfo``. At
  make time, Automake's ``missing`` wrapper runs ``makeinfo --version`` only
  as an existence and exit-status probe and then calls, for example,
  ``makeinfo -I . -o flex.info flex.texi``. Fifteen different first lines,
  including an empty one and one with a failing exit status, led to the
  same behaviour. The required properties are exit status 0 for
  ``--version`` and a successful conversion command that writes the file
  named by ``-o``.
* As supplementary evidence, the ``configure`` of binutils 2.45 (copyleft;
  run, not read) was exercised with the same technique. It enables
  ``makeinfo`` only when the output of ``--version`` contains the lower-case
  word ``texinfo`` followed by non-digits and a version number of at least
  4.7 (4.6 was rejected; ``Texinfo`` with a capital letter was rejected; so
  was a line without such a version). Otherwise it substitutes the
  ``missing`` wrapper and the build continues without documentation, so
  rejection is not fatal.

The chosen form satisfies both: the lower-case word ``texinfo`` precedes the
compatibility version, no earlier digits are needed, and ``texforge
0.1.0`` appears before it so that the first run of digits in the line is
not mistaken for the version. In the binutils experiment the chosen line,
``(texforge 0.1.0, texinfo-compatible) 7.2``, was accepted, as were other
versions from 4.7 to 10.1 in the same form, while
``(texforge, Texinfo-compatible) 7.2`` was not.

Build consequence
-----------------

When a build accepts texforge as ``makeinfo``, regenerated ``.info`` files
are stubs. Packages that install pre-generated Info files and rebuild them
only when their Texinfo source is newer will normally keep the originals.
A package recipe that must ship real documentation has to supply it by other
means.

install-info
============

Behaviour was derived from running the reference tool on hand-written
``dir`` files and Info files; the scenarios are in ``tests/ii_cases.sh``.

Directory file model
--------------------

A ``dir`` file is a header ending in the line ``* Menu:``, optional lead
lines, sections, and an optional tail starting at a 0x1F line. A section is
a heading line (non-blank, not starting with ``*`` or white space) followed
by entry lines (starting with ``*``), their continuation lines (starting
with white space) and blank lines. Without a ``* Menu:`` line the file is
treated as empty and recreated with a header. A created file starts with a
short header written by texforge and a blank line.

Reading the Info file
---------------------

Only the part before the first 0x1F line is scanned. An
``INFO-DIR-SECTION`` line names a section; a
``START-INFO-DIR-ENTRY`` ... ``END-INFO-DIR-ENTRY`` block holds entries. A
block applies to the section lines declared since the previous block, or to
those of the previous block if there are none, or to ``Miscellaneous``. A
section line that no block uses still creates an empty section. A file
without any 0x1F is rejected (status 1); a file without entries only gives a
warning and still creates the directory file. When the named file is
missing, the same name with ``.gz``, ``.bz2`` or ``.xz`` is tried; names
with those suffixes are read through ``gzip -dc``, ``bzip2 -dc`` or ``xz
-dc`` (``popen``).

Adding
------

* Target sections: the sections matched by ``--regex`` (ignoring case,
  basic regular expressions), then those given by ``--section``; when
  neither is present, the sections from the file. ``--section R SEC`` means
  ``--regex=R``, ``--section=SEC`` as a fallback if nothing matches, and
  ``--add-once``. The two-argument form is recognised when the command line
  holds more operands than the Info and directory files need.
* A missing section is created. Its position is before the first existing
  section whose name sorts after it, comparing ignoring case; if there is
  none, at the end. Section names are matched exactly (case-sensitive).
* An entry replaces an existing entry of the same name in the same section
  (``--keep-old`` keeps the old one and drops the new one).
* Entries are placed by name (byte comparison). In a section created for
  the occasion they are sorted. In an existing section the entries of one
  Info file are processed from last to first; each goes before the first
  original entry whose name sorts after its own, and an entry for which
  there is none goes before the position used by the entry processed
  before it (the end of the section for the first). This reproduces the
  reference ordering for unsorted sections and for multiple entries.
* Formatting: the head (up to the first period followed by white space)
  is padded with spaces to column 32, so descriptions start at column 33
  (``--calign``). If the head is longer, the description starts on the next
  line at the same column. Continuation lines of the entry are joined with
  one space (two after a period). The description is wrapped so that a
  first-line text ends before ``--max-width`` minus one; later lines are
  indented to ``--align`` minus one and may hold ``--max-width`` minus one
  characters of text, as the reference tool does, and keep a trailing space
  where they break. ``--no-indent`` keeps entries as written. Entries
  without a ``(file)`` part, such as ``* Name::``, are left alone.
* ``--entry``/``--item`` replace the entries from the file;
  ``--name``/``--description`` build one.

Removing
--------

``--remove`` and ``--delete`` read the Info file (a missing one is an
error, status 1) and delete every entry whose parenthesised file name,
reduced to its basename without compression suffix and ``.info``, equals
that of the Info file. ``--remove-exactly`` requires an exact basename match.
Sections left without entries are removed together with their trailing blank
lines, unless ``--keep-old``. Finding nothing is a warning. A missing
directory file is a warning and is not created.

Other options
-------------

``--test`` and ``--dry-run`` print a notice and leave the file alone (a
missing directory file is then an error). ``--debug`` reports the files
read and written on standard output. ``--quiet`` and ``--silent`` suppress
warnings. ``--defsection`` is accepted; the reference tool ignores it, so
the default section stays ``Miscellaneous``. ``--info-dir=D`` is
``--dir-file=D/dir``.

Differences from the reference tool
-----------------------------------

* The header of a newly created ``dir`` file uses different wording.
* An entry description of a single character is dropped by the reference
  tool in some cases; texforge keeps it.
* Specifying the same ``--section`` twice creates a duplicate section in the
  reference tool; texforge adds the entry once.
* The reference tool writes a new file (resetting permissions); texforge
  rewrites the file in place.
* ``dir.gz`` and the ``--regex`` flavour beyond POSIX basic expressions are
  not supported.

Portability and build
=====================

* Strict ``-std=c99 -Wall -Wextra -pedantic``; ``_POSIX_C_SOURCE`` 200809L
  is set in ``src/posix.h``. No GNU extensions: option parsing is written by
  hand instead of ``getopt_long``, and no ``strcasecmp`` or ``asprintf`` is
  used. Only libc is linked.
* The ``Makefile`` uses only POSIX make syntax (suffix rules, plain macros,
  no pattern rules, no ``$(wildcard)``). ``install`` honours ``DESTDIR``,
  ``PREFIX``, ``BINDIR`` and ``MANDIR`` and links ``texi2any`` to
  ``makeinfo``.
* The programs were built and tested with GCC 15.2 on glibc, including a
  run under AddressSanitizer and UndefinedBehaviorSanitizer. Neither clang,
  bmake nor musl was available in the build image; the code avoids
  glibc-only interfaces and the Makefile avoids GNU make syntax, but those
  combinations have not been run.

Tests
=====

``make check`` runs ``tests/run.sh``. Each ``tests/t_*.sh`` file is a POSIX
shell script.

``t_makeinfo_naming.sh``
    Output names for every case in ``tests/naming.tbl``.

``t_makeinfo_stubs.sh``
    Structure of every stub, the Info tag table offset, installation of the
    Info stub with ``install-info``, XML well-formedness (``xmllint`` or
    ``python3`` when present).

``t_makeinfo_options.sh``
    Version and help output, name independence, unknown options, error
    statuses, include search order, conditionals.

``t_install_info.sh``
    The scenarios of ``tests/ii_cases.sh`` against ``tests/expected``
    (the text from the ``* Menu:`` line on), plus option and error checks.

``t_diff_makeinfo.sh``, ``t_diff_install_info.sh``
    Differential tests. They run only with ``TEXFORGE_DIFF=1`` and the
    reference ``makeinfo`` and ``install-info`` in ``PATH``, that is, inside
    the build container. They compare output file names and exit status for
    the naming table, and the ``dir`` text from ``* Menu:`` on and the exit
    status for every install-info scenario. For split HTML only
    ``index.html`` is compared, since the stub writes nothing else.

The expected files in ``tests/expected`` were produced by running the
reference tool on the scenarios.

Known gaps
==========

* No Texinfo conversion: all outputs are stubs.
* Info output is never split; split HTML has ``index.html`` only; no
  per-node redirection files.
* Customization variables (``-c``) are ignored, including those that change
  output names.
* Macros are not expanded by ``-E``.
* ``--pdf``, ``--dvi``, ``--ps``, ``--epub3`` and ``--latex`` write nothing.
* A missing ``@include`` is a warning, not an error.
* Locale handling: names and sorting use byte and ASCII comparison.
* install-info: see the differences listed above.
