/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <stdlib.h>
#include <string.h>

#include "outname.h"

static char *
join2(const char *a, const char *b)
{
	sbuf s;
	char *r;

	sb_init(&s);
	sb_puts(&s, a);
	sb_puts(&s, b);
	r = s.s;
	return r;
}

static char *
join_path(const char *dir, const char *file)
{
	sbuf s;
	size_t n = strlen(dir);

	sb_init(&s);
	sb_puts(&s, dir);
	if (n > 0 && dir[n - 1] != '/')
		sb_putc(&s, '/');
	sb_puts(&s, file);
	return s.s;
}

/* DEST without trailing slashes (a lone "/" stays). */
static char *
trim_slashes(const char *d)
{
	size_t n = strlen(d);

	while (n > 1 && d[n - 1] == '/')
		n--;
	return xstrndup(d, n);
}

void
outname_plan(const struct out_request *rq, const struct texi_doc *doc,
    struct out_plan *plan)
{
	const char *in = strcmp(doc->input, "-") == 0 ? "stdin" : doc->input;
	char *stem;		/* with directories, no extension */
	const char *stem_base;
	char *defpath = NULL;	/* default output file, NULL for stdout */
	char *defname;		/* file name used when -o names a directory */
	int split = rq->fmt == TEXI_HTML && !rq->no_split;
	int text = rq->fmt == TEXI_PLAINTEXT ||
	    (rq->fmt == TEXI_INFO && rq->no_headers);

	memset(plan, 0, sizeof *plan);
	if (doc->setfilename != NULL)
		stem = path_strip_ext(doc->setfilename);
	else
		stem = path_strip_ext(path_base(in));
	stem_base = path_base(stem);

	switch (rq->fmt) {
	case TEXI_INFO:
		defpath = doc->setfilename != NULL ?
		    xstrdup(doc->setfilename) : join2(stem, ".info");
		break;
	case TEXI_HTML:
		defpath = split ? join2(stem_base, "_html") :
		    join2(stem, ".html");
		break;
	case TEXI_DOCBOOK:
	case TEXI_XML:
		defpath = join2(stem, ".xml");
		break;
	default:
		break;
	}
	if (text && rq->fmt == TEXI_PLAINTEXT) {
		free(defpath);
		defpath = NULL;
		defname = join2(stem_base, ".txt");
	} else if (text) {
		defname = xstrdup(path_base(defpath));
		free(defpath);
		defpath = NULL;
	} else {
		defname = xstrdup(path_base(defpath));
	}

	if (rq->dest != NULL && strcmp(rq->dest, "-") == 0) {
		plan->to_stdout = 1;
	} else if (rq->dest != NULL && (rq->dest_is_dir || rq->index == 0)) {
		char *d = trim_slashes(rq->dest);

		if (split)
			plan->path = join_path(d, "index.html");
		else if (rq->dest_is_dir)
			plan->path = join_path(d, defname);
		else
			plan->path = xstrdup(rq->dest);
		plan->split_dir = split;
		free(d);
	} else if (text) {
		plan->to_stdout = 1;
	} else if (split) {
		plan->path = join_path(defpath, "index.html");
		plan->split_dir = 1;
	} else {
		plan->path = xstrdup(defpath);
	}

	if (plan->to_stdout)
		plan->name = text ? xstrdup(defname) : xstrdup(path_base(
		    defpath != NULL ? defpath : defname));
	else
		plan->name = xstrdup(path_base(plan->path));
	free(defpath);
	free(defname);
	free(stem);
}

void
outname_free(struct out_plan *plan)
{
	free(plan->path);
	free(plan->name);
	memset(plan, 0, sizeof *plan);
}
