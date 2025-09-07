.. SPDX-License-Identifier: 0BSD

========
texforge
========

``texforge`` stands in for the Texinfo tools during Curve Linux package
builds. It provides ``makeinfo`` (also installed as ``texi2any``) and
``install-info``, written in C99 and licensed 0BSD.

Scope
=====

Stage 1 (current)
    A build-system satisfier.

    * Accepts the ``makeinfo`` and ``install-info`` command lines that
      build systems use.
    * Prints a version string that ``configure`` checks accept.
    * Writes the output files a build expects, as minimal valid stubs.
    * Exits successfully, so documentation steps never break a build.

Later stages
    The code is structured so that a real Texinfo to Info and plain-text
    converter can replace the stub output, one command at a time.

``texi2dvi`` and ``texi2pdf`` are not provided.

Clean-room rule
===============

``texforge`` is written without reference to GNU Texinfo source code.
Its behaviour is derived from:

* the command-line interfaces observed by running the tools as black
  boxes;
* the invocations recorded in Curve's build traces;
* the documented Info file format.

License
=======

0BSD. See ``COPYING``.
