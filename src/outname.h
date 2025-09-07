/* SPDX-License-Identifier: 0BSD */
#ifndef TEXFORGE_OUTNAME_H
#define TEXFORGE_OUTNAME_H

/*
 * Output naming.  Given the options and the scanned document this module
 * decides where one input file's output goes.  The rules were derived by
 * running a reference converter on test documents; see docs/design.rst.
 */

#include "texi.h"

struct out_request {
	enum texi_format fmt;
	int no_split;		/* --no-split seen last */
	int no_headers;		/* --no-headers */
	const char *dest;	/* argument of -o, or NULL */
	int dest_is_dir;	/* dest ends in '/' or names an existing directory */
	int index;		/* position of the input on the command line */
};

struct out_plan {
	int to_stdout;
	char *path;		/* file to create; NULL when to_stdout */
	char *name;		/* file name recorded inside the output */
	int split_dir;		/* path is DIR/index.html of a split HTML set */
};

void outname_plan(const struct out_request *rq, const struct texi_doc *doc,
    struct out_plan *plan);
void outname_free(struct out_plan *plan);

#endif
