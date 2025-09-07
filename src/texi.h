/* SPDX-License-Identifier: 0BSD */
#ifndef TEXFORGE_TEXI_H
#define TEXFORGE_TEXI_H

/*
 * Texinfo reader.
 *
 * Two layers live here, both independent of any output backend:
 *
 *  - the lexer: texi_lex_line() recognises a line that begins with an
 *    @-command and splits it into the command name and its argument text;
 *    texi_flatten() turns inline markup in a short argument into plain
 *    text;
 *
 *  - the document scanner: texi_read() walks a file (expanding @include
 *    through the -I/-P search path, honouring conditionals and -D/-U
 *    variables) and records the metadata that backends and install-info
 *    need: @setfilename, @settitle, @top, @node names, @dircategory and
 *    @direntry blocks.
 *
 * A converter that understands the full language would replace the
 * scanner with a parser built on the same lexer; backends already consume
 * a struct texi_doc and nothing else.
 */

#include <stddef.h>

#include "util.h"

enum texi_format {
	TEXI_INFO,
	TEXI_HTML,
	TEXI_PLAINTEXT,
	TEXI_DOCBOOK,
	TEXI_XML,
	TEXI_NFORMATS
};

/* Indexes for the --ifFORMAT / --no-ifFORMAT switches. */
enum texi_cond {
	COND_INFO,
	COND_HTML,
	COND_PLAINTEXT,
	COND_DOCBOOK,
	COND_XML,
	COND_TEX,
	COND_LATEX,
	COND_COUNT
};

struct texi_opts {
	enum texi_format fmt;
	int cond_force[COND_COUNT];	/* -1 default, 0 off, 1 on */
	strlist inc_dirs;		/* search order, -P entries first */
	strlist defs;			/* "D" + "VAR VAL" or "U" + "VAR" */
	int warn;			/* print warnings */
};

struct texi_dirblock {
	strlist categories;		/* @dircategory lines before the block */
	sbuf text;			/* body lines, each ending in newline */
};

struct texi_doc {
	char *input;			/* path as given, "-" for stdin */
	char *setfilename;		/* NULL when absent */
	char *settitle;
	char *top_title;
	strlist nodes;
	struct texi_dirblock *blocks;
	size_t nblocks;
	size_t blocks_cap;
	sbuf expanded;			/* source after @include expansion */
};

struct texi_cmd {
	char name[40];
	const char *args;		/* inside the line buffer, NOT terminated */
	size_t args_len;		/* trimmed, comment removed */
};

/* Lexer. */
int texi_lex_line(const char *line, size_t len, struct texi_cmd *c);
char *texi_flatten(const char *s, size_t len);

/* Scanner. */
void texi_opts_init(struct texi_opts *o);
void texi_opts_free(struct texi_opts *o);
void texi_doc_init(struct texi_doc *d);
void texi_doc_free(struct texi_doc *d);

/*
 * Reads PATH ("-" is standard input).  Returns 0 on success.  Returns -1
 * after printing a diagnostic if the main file cannot be read.  Problems
 * inside the text (missing @include files, unknown commands) are warnings
 * only.
 */
int texi_read(struct texi_doc *d, const char *path, const struct texi_opts *o);

/* Best title for stubs: @settitle, else @top, else FALLBACK. */
const char *texi_doc_title(const struct texi_doc *d, const char *fallback);

#endif
