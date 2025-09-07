/* SPDX-License-Identifier: 0BSD */
/*
 * makeinfo / texi2any: command-line driver.
 *
 * Stage 1: accept the command lines that build systems pass, read each
 * input with the Texinfo reader, and write a stub in the requested format
 * to the file name a build expects.  Options that the program does not use
 * are accepted and ignored; unknown options never fail the build.
 */
#include "posix.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "backend.h"
#include "outname.h"
#include "texi.h"
#include "util.h"
#include "version.h"

enum opt_id {
	O_IGNORE,
	O_OUTPUT,
	O_INC_APPEND,
	O_INC_PREPEND,
	O_DEFINE,
	O_UNDEFINE,
	O_MACRO_EXPAND,
	O_HTML,
	O_PLAINTEXT,
	O_DOCBOOK,
	O_XML,
	O_INFO,
	O_UNSUPPORTED,
	O_NO_HEADERS,
	O_NO_SPLIT,
	O_SPLIT,
	O_NO_WARN,
	O_VERBOSE,
	O_INTERNAL_LINKS,
	O_IF,
	O_NO_IF,
	O_VERSION,
	O_HELP
};

struct opt {
	const char *name;	/* long name without leading dashes, or NULL */
	char shortc;		/* short letter, or 0 */
	int takes_arg;		/* 0 none, 1 required, 2 optional (=VALUE) */
	enum opt_id id;
	int arg;		/* extra datum for the id */
};

static const struct opt options[] = {
	{ "output", 'o', 1, O_OUTPUT, 0 },
	{ NULL, 'I', 1, O_INC_APPEND, 0 },
	{ NULL, 'P', 1, O_INC_PREPEND, 0 },
	{ NULL, 'D', 1, O_DEFINE, 0 },
	{ NULL, 'U', 1, O_UNDEFINE, 0 },
	{ "macro-expand", 'E', 1, O_MACRO_EXPAND, 0 },
	{ "set-customization-variable", 'c', 1, O_IGNORE, 0 },
	{ "html", 0, 0, O_HTML, 0 },
	{ "plaintext", 0, 0, O_PLAINTEXT, 0 },
	{ "docbook", 0, 0, O_DOCBOOK, 0 },
	{ "xml", 0, 0, O_XML, 0 },
	{ "info", 0, 0, O_INFO, 0 },
	{ "epub3", 0, 0, O_UNSUPPORTED, 0 },
	{ "latex", 0, 0, O_UNSUPPORTED, 0 },
	{ "dvi", 0, 0, O_UNSUPPORTED, 0 },
	{ "dvipdf", 0, 0, O_UNSUPPORTED, 0 },
	{ "ps", 0, 0, O_UNSUPPORTED, 0 },
	{ "pdf", 0, 0, O_UNSUPPORTED, 0 },
	{ "no-headers", 0, 0, O_NO_HEADERS, 0 },
	{ "no-split", 0, 0, O_NO_SPLIT, 0 },
	{ "split", 0, 2, O_SPLIT, 0 },
	{ "no-warn", 0, 0, O_NO_WARN, 0 },
	{ "verbose", 'v', 0, O_VERBOSE, 0 },
	{ "internal-links", 0, 1, O_INTERNAL_LINKS, 0 },
	{ "version", 0, 0, O_VERSION, 0 },
	{ "help", 0, 0, O_HELP, 0 },
	{ "force", 'F', 0, O_IGNORE, 0 },
	{ "no-validate", 0, 0, O_IGNORE, 0 },
	{ "enable-encoding", 0, 0, O_IGNORE, 0 },
	{ "disable-encoding", 0, 0, O_IGNORE, 0 },
	{ "number-sections", 0, 0, O_IGNORE, 0 },
	{ "no-number-sections", 0, 0, O_IGNORE, 0 },
	{ "trace-includes", 0, 0, O_IGNORE, 0 },
	{ "node-files", 0, 0, O_IGNORE, 0 },
	{ "no-node-files", 0, 0, O_IGNORE, 0 },
	{ "transliterate-file-names", 0, 0, O_IGNORE, 0 },
	{ "error-limit", 0, 1, O_IGNORE, 0 },
	{ "fill-column", 0, 1, O_IGNORE, 0 },
	{ "paragraph-indent", 0, 1, O_IGNORE, 0 },
	{ "footnote-style", 0, 1, O_IGNORE, 0 },
	{ "split-size", 0, 1, O_IGNORE, 0 },
	{ "css-include", 0, 1, O_IGNORE, 0 },
	{ "css-ref", 0, 1, O_IGNORE, 0 },
	{ "document-language", 0, 1, O_IGNORE, 0 },
	{ "conf-dir", 0, 1, O_IGNORE, 0 },
	{ "init-file", 0, 1, O_IGNORE, 0 },
	{ "Xopt", 0, 1, O_IGNORE, 0 },
	{ "ifinfo", 0, 0, O_IF, COND_INFO },
	{ "ifhtml", 0, 0, O_IF, COND_HTML },
	{ "ifplaintext", 0, 0, O_IF, COND_PLAINTEXT },
	{ "ifdocbook", 0, 0, O_IF, COND_DOCBOOK },
	{ "ifxml", 0, 0, O_IF, COND_XML },
	{ "iftex", 0, 0, O_IF, COND_TEX },
	{ "iflatex", 0, 0, O_IF, COND_LATEX },
	{ "no-ifinfo", 0, 0, O_NO_IF, COND_INFO },
	{ "no-ifhtml", 0, 0, O_NO_IF, COND_HTML },
	{ "no-ifplaintext", 0, 0, O_NO_IF, COND_PLAINTEXT },
	{ "no-ifdocbook", 0, 0, O_NO_IF, COND_DOCBOOK },
	{ "no-ifxml", 0, 0, O_NO_IF, COND_XML },
	{ "no-iftex", 0, 0, O_NO_IF, COND_TEX },
	{ "no-iflatex", 0, 0, O_NO_IF, COND_LATEX },
};

#define NOPTIONS (sizeof options / sizeof options[0])

struct config {
	enum texi_format fmt;
	const char *unsupported;	/* name of an unsupported format */
	int no_headers;
	int no_split;
	const char *dest;
	const char *macro_expand;
	const char *internal_links;
	int verbose;
	struct texi_opts topts;
	strlist prepend;		/* -P directories, last given first */
	strlist inputs;
};

static void
print_version(void)
{
	printf("%s\n\n", TEXFORGE_VERSION_FIRST_LINE("texi2any"));
	printf("texforge %s is a stand-in for the Texinfo converter. It "
	    "accepts the\ncommand line and writes stub output; it does not "
	    "translate Texinfo.\n", TEXFORGE_VERSION);
	printf("License 0BSD: <https://spdx.org/licenses/0BSD.html>.\n");
}

static void
print_help(void)
{
	printf(
"Usage: makeinfo [OPTION]... TEXINFO-FILE...\n"
"\n"
"Stand-in for the Texinfo converter. Reads each TEXINFO-FILE and writes a\n"
"stub document in the requested format. Behaves identically as texi2any.\n"
"\n"
"Output format (default is Info):\n"
"      --info, --html, --plaintext, --docbook, --xml\n"
"\n"
"Output options:\n"
"  -o, --output=DEST     output file, or directory if DEST ends in '/' or\n"
"                          already is one; '-' means standard output.\n"
"      --no-split        write one HTML file instead of a directory.\n"
"      --split=TYPE      split HTML output (always done unless --no-split).\n"
"      --no-headers      write Info as plain text, to standard output.\n"
"  -E, --macro-expand=FILE  write the @include-expanded source to FILE.\n"
"      --internal-links=FILE  write an index of HTML files to FILE.\n"
"\n"
"Input options:\n"
"  -I DIR                append DIR to the @include search path.\n"
"  -P DIR                prepend DIR to the @include search path.\n"
"  -D VAR, -U VAR        define or undefine a conditional variable.\n"
"      --ifFORMAT, --no-ifFORMAT  force conditionals on or off.\n"
"\n"
"Other options:\n"
"      --no-warn         suppress warnings.\n"
"  -v, --verbose         say which files are written.\n"
"      --help, --version\n"
"\n"
"Options of the full converter that this program does not use are\n"
"accepted and ignored: --force, --no-validate, --fill-column,\n"
"--paragraph-indent, --css-include, --css-ref, --number-sections,\n"
"--enable-encoding, --disable-encoding, -c VAR=VAL, and others.\n");
}

/* Finds an option by exact name or unique prefix of its long name. */
static const struct opt *
find_long(const char *name, size_t n)
{
	const struct opt *found = NULL;
	size_t i;
	int ambiguous = 0;

	for (i = 0; i < NOPTIONS; i++) {
		const char *on = options[i].name;

		if (on == NULL || strncmp(on, name, n) != 0)
			continue;
		if (on[n] == '\0')
			return &options[i];
		if (found != NULL && found->id != options[i].id)
			ambiguous = 1;
		found = &options[i];
	}
	return ambiguous ? NULL : found;
}

static const struct opt *
find_short(int c)
{
	size_t i;

	for (i = 0; i < NOPTIONS; i++)
		if (options[i].shortc == c)
			return &options[i];
	return NULL;
}

/* Applies one recognised option. Returns non-zero to stop with that status. */
static int
apply(struct config *cf, const struct opt *op, const char *val, const char *raw)
{
	char *t;

	switch (op->id) {
	case O_OUTPUT:
		cf->dest = val;
		break;
	case O_INC_APPEND:
		sl_push(&cf->topts.inc_dirs, val);
		break;
	case O_INC_PREPEND:
		sl_push(&cf->prepend, val);
		break;
	case O_DEFINE:
	case O_UNDEFINE:
		t = xmalloc(strlen(val) + 2);
		t[0] = op->id == O_DEFINE ? 'D' : 'U';
		strcpy(t + 1, val);
		sl_push(&cf->topts.defs, t);
		free(t);
		break;
	case O_MACRO_EXPAND:
		cf->macro_expand = val;
		break;
	case O_HTML:
		cf->fmt = TEXI_HTML;
		cf->unsupported = NULL;
		break;
	case O_PLAINTEXT:
		cf->fmt = TEXI_PLAINTEXT;
		cf->unsupported = NULL;
		break;
	case O_DOCBOOK:
		cf->fmt = TEXI_DOCBOOK;
		cf->unsupported = NULL;
		break;
	case O_XML:
		cf->fmt = TEXI_XML;
		cf->unsupported = NULL;
		break;
	case O_INFO:
		cf->fmt = TEXI_INFO;
		cf->unsupported = NULL;
		break;
	case O_UNSUPPORTED:
		cf->unsupported = op->name;
		break;
	case O_NO_HEADERS:
		cf->no_headers = 1;
		break;
	case O_NO_SPLIT:
		cf->no_split = 1;
		break;
	case O_SPLIT:
		cf->no_split = 0;
		break;
	case O_NO_WARN:
		cf->topts.warn = 0;
		break;
	case O_VERBOSE:
		cf->verbose = 1;
		break;
	case O_INTERNAL_LINKS:
		cf->internal_links = val;
		break;
	case O_IF:
		cf->topts.cond_force[op->arg] = 1;
		break;
	case O_NO_IF:
		cf->topts.cond_force[op->arg] = 0;
		break;
	case O_VERSION:
		print_version();
		return 1;
	case O_HELP:
		print_help();
		return 1;
	case O_IGNORE:
		break;
	}
	(void)raw;
	return 0;
}

/* Returns 0 to continue, or 1 + status to exit immediately. */
static int
parse_args(struct config *cf, int argc, char **argv)
{
	int i;
	int only_files = 0;

	for (i = 1; i < argc; i++) {
		const char *a = argv[i];

		if (only_files || a[0] != '-' || a[1] == '\0') {
			sl_push(&cf->inputs, a);
			continue;
		}
		if (strcmp(a, "--") == 0) {
			only_files = 1;
			continue;
		}
		if (a[1] == '-') {
			const char *eq = strchr(a + 2, '=');
			size_t n = eq != NULL ? (size_t)(eq - a - 2) :
			    strlen(a + 2);
			const struct opt *op = find_long(a + 2, n);
			const char *val = NULL;

			if (op == NULL)
				continue;	/* unknown: ignored */
			if (op->takes_arg == 1) {
				if (eq != NULL)
					val = eq + 1;
				else if (i + 1 < argc)
					val = argv[++i];
				else
					continue;
			} else if (op->takes_arg == 2 && eq != NULL) {
				val = eq + 1;
			}
			if (apply(cf, op, val, a))
				return 1;
			continue;
		}
		/* Cluster of short options. */
		{
			const char *p = a + 1;

			while (*p != '\0') {
				const struct opt *op = find_short(*p);
				const char *val = NULL;

				p++;
				if (op == NULL)
					continue;
				if (op->takes_arg == 1) {
					if (*p != '\0')
						val = p;
					else if (i + 1 < argc)
						val = argv[++i];
					p = "";
					if (val == NULL)
						continue;
				}
				if (apply(cf, op, val, a))
					return 1;
			}
		}
	}
	return 0;
}

static int
write_text_file(const char *path, const char *data, size_t len)
{
	FILE *fp;

	if (strcmp(path, "-") == 0) {
		fwrite(data, 1, len, stdout);
		return ferror(stdout) ? -1 : 0;
	}
	if (path_mkparents(path) != 0)
		return -1;
	fp = fopen(path, "w");
	if (fp == NULL)
		return -1;
	if (fwrite(data, 1, len, fp) != len) {
		fclose(fp);
		return -1;
	}
	return fclose(fp) == 0 ? 0 : -1;
}

struct run_state {
	strlist written;
};

static int
produce(struct config *cf, struct run_state *rs, const struct texi_doc *doc,
    int index, int dest_is_dir)
{
	struct out_request rq;
	struct out_plan plan;
	struct emit_args ea;
	const struct backend *be;
	FILE *fp;
	int rc = 0;
	size_t i;

	rq.fmt = cf->fmt;
	rq.no_split = cf->no_split;
	rq.no_headers = cf->no_headers;
	rq.dest = cf->dest;
	rq.dest_is_dir = dest_is_dir;
	rq.index = index;
	outname_plan(&rq, doc, &plan);

	/* Info without node headers is plain text. */
	be = backend_for(cf->fmt);
	if (cf->fmt == TEXI_INFO && cf->no_headers)
		be = backend_for(TEXI_PLAINTEXT);
	ea.out_name = plan.name;
	ea.input = path_base(doc->input);

	if (plan.to_stdout) {
		if (be->emit(stdout, doc, &ea) != 0 || fflush(stdout) != 0) {
			msg_error("error writing standard output: %s",
			    strerror(errno));
			rc = 1;
		}
		outname_free(&plan);
		return rc;
	}
	for (i = 0; i < rs->written.n; i++) {
		if (strcmp(rs->written.v[i], plan.path) == 0) {
			if (cf->topts.warn)
				msg_warn("overwriting file: %s", plan.path);
			break;
		}
	}
	if (i == rs->written.n)
		sl_push(&rs->written, plan.path);
	if (cf->verbose)
		fprintf(stderr, "%s: writing %s\n", msg_prog(), plan.path);
	if (path_mkparents(plan.path) != 0) {
		msg_error("could not create directory for %s: %s", plan.path,
		    strerror(errno));
		rc = 1;
	} else if ((fp = fopen(plan.path, "w")) == NULL) {
		msg_error("could not open %s for writing: %s", plan.path,
		    strerror(errno));
		rc = 1;
	} else {
		if (be->emit(fp, doc, &ea) != 0 || fclose(fp) != 0) {
			msg_error("error writing %s: %s", plan.path,
			    strerror(errno));
			rc = 1;
		}
	}
	if (rc == 0 && cf->internal_links != NULL && cf->fmt == TEXI_HTML) {
		const char *line = plan.split_dir ?
		    "index.html\ttoc\tTop\n" : "\ttoc\tTop\n";

		if (write_text_file(cf->internal_links, line,
		    strlen(line)) != 0) {
			msg_error("could not write %s: %s", cf->internal_links,
			    strerror(errno));
			rc = 1;
		}
	}
	outname_free(&plan);
	return rc;
}

int
main(int argc, char **argv)
{
	struct config cf;
	struct run_state rs;
	size_t i;
	int rc = 0, r, dest_is_dir = 0;

	msg_set_prog("makeinfo");
	memset(&cf, 0, sizeof cf);
	texi_opts_init(&cf.topts);
	sl_init(&cf.prepend);
	sl_init(&cf.inputs);
	sl_init(&rs.written);

	r = parse_args(&cf, argc, argv);
	if (r != 0) {
		rc = fflush(stdout) == 0 ? 0 : 1;
		goto done;
	}

	/* -P directories come first, the last one given first of all. */
	{
		strlist ordered;

		sl_init(&ordered);
		for (i = cf.prepend.n; i > 0; i--)
			sl_push(&ordered, cf.prepend.v[i - 1]);
		for (i = 0; i < cf.topts.inc_dirs.n; i++)
			sl_push(&ordered, cf.topts.inc_dirs.v[i]);
		sl_free(&cf.topts.inc_dirs);
		cf.topts.inc_dirs = ordered;
	}

	if (cf.inputs.n == 0) {
		if (isatty(0)) {
			msg_error("missing file argument.");
			fprintf(stderr, "Try `makeinfo --help' for more "
			    "information.\n");
			rc = 1;
			goto done;
		}
		sl_push(&cf.inputs, "-");
	}
	if (cf.dest != NULL && strcmp(cf.dest, "-") != 0) {
		size_t n = strlen(cf.dest);

		dest_is_dir = (n > 0 && cf.dest[n - 1] == '/') ||
		    path_is_dir(cf.dest);
	}
	cf.topts.fmt = cf.fmt;

	for (i = 0; i < cf.inputs.n; i++) {
		struct texi_doc doc;

		texi_doc_init(&doc);
		if (texi_read(&doc, cf.inputs.v[i], &cf.topts) != 0) {
			rc = 1;
			texi_doc_free(&doc);
			continue;
		}
		if (cf.macro_expand != NULL && i == 0 &&
		    write_text_file(cf.macro_expand, doc.expanded.s,
		    doc.expanded.len) != 0) {
			msg_error("could not write %s: %s", cf.macro_expand,
			    strerror(errno));
			rc = 1;
		}
		if (cf.unsupported != NULL) {
			if (cf.topts.warn)
				msg_warn("--%s output is not supported; "
				    "nothing written for %s", cf.unsupported,
				    cf.inputs.v[i]);
		} else if (produce(&cf, &rs, &doc, (int)i, dest_is_dir) != 0) {
			rc = 1;
		}
		texi_doc_free(&doc);
	}
	if (fflush(stdout) != 0)
		rc = 1;

done:
	sl_free(&rs.written);
	sl_free(&cf.inputs);
	sl_free(&cf.prepend);
	texi_opts_free(&cf.topts);
	return rc;
}
