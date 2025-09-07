/* SPDX-License-Identifier: 0BSD */
#ifndef TEXFORGE_VERSION_H
#define TEXFORGE_VERSION_H

/* Release version of texforge itself. */
#ifndef TEXFORGE_VERSION
#define TEXFORGE_VERSION "0.1.0"
#endif

/*
 * Texinfo release whose command-line behaviour texforge imitates.  This is
 * the number that "--version" advertises as the tool version, because
 * build-system probes compare it against a minimum.  Override at compile
 * time with -DTEXFORGE_COMPAT_VERSION=\"X.Y\".
 */
#ifndef TEXFORGE_COMPAT_VERSION
#define TEXFORGE_COMPAT_VERSION "7.2"
#endif

/*
 * First line of "--version" for both programs.  The word "texinfo" must
 * appear in lower case, followed by the compatibility version; see
 * docs/design.rst for the evidence behind this form.  The first
 * parenthesis names the real implementation and does not claim to be
 * another project.
 */
#define TEXFORGE_VERSION_FIRST_LINE(prog) \
	prog " (texforge " TEXFORGE_VERSION ", texinfo-compatible) " \
	TEXFORGE_COMPAT_VERSION

#endif
