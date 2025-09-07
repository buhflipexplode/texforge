/* SPDX-License-Identifier: 0BSD */
#ifndef TEXFORGE_BACKEND_H
#define TEXFORGE_BACKEND_H

/*
 * Output backends.  A backend turns a struct texi_doc into one output
 * document.  In stage 1 every backend writes a stub that reports the
 * document title and states that no conversion took place; a converter
 * replaces the body of the function for its format and keeps the
 * signature.
 */

#include <stdio.h>

#include "texi.h"

struct emit_args {
	const char *out_name;	/* name recorded inside the output */
	const char *input;	/* name of the Texinfo source */
};

typedef int (*emit_fn)(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args);

struct backend {
	const char *name;
	enum texi_format fmt;
	emit_fn emit;
};

int emit_info(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args);
int emit_plaintext(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args);
int emit_html(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args);
int emit_docbook(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args);
int emit_xml(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args);

/* Registry used by the driver. */
const struct backend *backend_for(enum texi_format fmt);

/* Wording shared by all stubs. */
const char *stub_note(void);

/* Writes S to FP with the XML/HTML special characters escaped. */
void xml_escape(sbuf *out, const char *s);

#endif
