/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>

#include "texi.h"

#define MAX_INCLUDE_DEPTH 50
#define MAX_COND 64

/* ------------------------------------------------------------------ */
/* Lexer                                                              */
/* ------------------------------------------------------------------ */

static int
is_name_start(int c)
{
	return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

static int
is_name_char(int c)
{
	return is_name_start(c) || (c >= '0' && c <= '9') || c == '-' ||
	    c == '_';
}

/* Length of S once a trailing "@c" or "@comment" is removed. */
static size_t
cut_comment(const char *s, size_t len)
{
	size_t i;

	for (i = 0; i < len; i++) {
		size_t j;

		if (s[i] != '@')
			continue;
		if (i + 1 < len && s[i + 1] == '@') {
			i++;
			continue;
		}
		if (i + 1 >= len || s[i + 1] != 'c')
			continue;
		j = i + 2;
		if (len - j >= 6 && strncmp(s + j, "omment", 6) == 0)
			j += 6;
		if (j == len || ascii_isspace((unsigned char)s[j]))
			return i;
	}
	return len;
}

int
texi_lex_line(const char *line, size_t len, struct texi_cmd *c)
{
	size_t i = 1, n = 0, end;

	if (len < 2 || line[0] != '@' || !is_name_start((unsigned char)line[1]))
		return 0;
	while (i < len && is_name_char((unsigned char)line[i])) {
		if (n + 1 < sizeof c->name)
			c->name[n++] = line[i];
		i++;
	}
	c->name[n] = '\0';
	while (i < len && ascii_isspace((unsigned char)line[i]))
		i++;
	end = i + cut_comment(line + i, len - i);
	while (end > i && ascii_isspace((unsigned char)line[end - 1]))
		end--;
	c->args = line + i;
	c->args_len = end - i;
	return 1;
}

struct subst {
	const char *name;
	const char *text;
};

static const struct subst substs[] = {
	{ "dots", "..." }, { "enddots", "..." }, { "TeX", "TeX" },
	{ "LaTeX", "LaTeX" }, { "copyright", "(C)" }, { "result", "=>" },
	{ "expansion", "==>" }, { "error", "error-->" }, { "bullet", "*" },
	{ "minus", "-" }, { "tie", " " }, { "equiv", "==" },
	{ "registeredsymbol", "(R)" }, { "pounds", "#" }, { "euro", "EUR" },
	{ "comma", "," }, { "hashchar", "#" }, { "atchar", "@" },
	{ "lbracechar", "{" }, { "rbracechar", "}" }, { "tab", " " },
	{ NULL, NULL }
};

char *
texi_flatten(const char *s, size_t len)
{
	sbuf out;
	size_t i = 0;
	int depth = 0;			/* removed opening braces */

	sb_init(&out);
	while (i < len) {
		char ch = s[i];

		if (ch == '@' && i + 1 < len) {
			char nx = s[i + 1];

			if (is_name_start((unsigned char)nx)) {
				char name[40];
				size_t n = 0;
				const struct subst *p;

				i++;
				while (i < len && is_name_char((unsigned char)s[i])) {
					if (n + 1 < sizeof name)
						name[n++] = s[i];
					i++;
				}
				name[n] = '\0';
				for (p = substs; p->name != NULL; p++)
					if (strcmp(p->name, name) == 0)
						break;
				if (p->name != NULL) {
					sb_puts(&out, p->text);
					if (i + 1 < len && s[i] == '{' &&
					    s[i + 1] == '}')
						i += 2;
				} else if (i < len && s[i] == '{') {
					i++;
					depth++;
				}
				continue;
			}
			/* "@@", "@{", "@}" and "@ ": keep the character. */
			sb_putc(&out, nx);
			i += 2;
			continue;
		}
		if (ch == '}' && depth > 0) {
			depth--;
			i++;
			continue;
		}
		sb_putc(&out, ch);
		i++;
	}
	return out.s;
}

/* ------------------------------------------------------------------ */
/* Scanner                                                            */
/* ------------------------------------------------------------------ */

void
texi_opts_init(struct texi_opts *o)
{
	int i;

	o->fmt = TEXI_INFO;
	for (i = 0; i < COND_COUNT; i++)
		o->cond_force[i] = -1;
	sl_init(&o->inc_dirs);
	sl_init(&o->defs);
	o->warn = 1;
}

void
texi_opts_free(struct texi_opts *o)
{
	sl_free(&o->inc_dirs);
	sl_free(&o->defs);
}

void
texi_doc_init(struct texi_doc *d)
{
	memset(d, 0, sizeof *d);
	sl_init(&d->nodes);
	sb_init(&d->expanded);
}

void
texi_doc_free(struct texi_doc *d)
{
	size_t i;

	free(d->input);
	free(d->setfilename);
	free(d->settitle);
	free(d->top_title);
	sl_free(&d->nodes);
	for (i = 0; i < d->nblocks; i++) {
		sl_free(&d->blocks[i].categories);
		sb_free(&d->blocks[i].text);
	}
	free(d->blocks);
	sb_free(&d->expanded);
	memset(d, 0, sizeof *d);
}

const char *
texi_doc_title(const struct texi_doc *d, const char *fallback)
{
	if (d->settitle != NULL && d->settitle[0] != '\0')
		return d->settitle;
	if (d->top_title != NULL && d->top_title[0] != '\0')
		return d->top_title;
	return fallback;
}

struct cond {
	int parent_active;
	int active;
	int is_set_clear;		/* @ifset/@ifclear accept @else */
};

struct reader {
	struct texi_doc *doc;
	const struct texi_opts *o;
	strlist vars;			/* names currently set */
	struct cond cond[MAX_COND];
	int ncond;
	strlist pending_cats;
	char *main_dir;
	int stop;			/* @bye seen */
};

static int
var_is_set(const struct reader *r, const char *name)
{
	size_t i;

	for (i = 0; i < r->vars.n; i++)
		if (strcmp(r->vars.v[i], name) == 0)
			return 1;
	return 0;
}

static void
var_set(struct reader *r, const char *name)
{
	if (!var_is_set(r, name))
		sl_push(&r->vars, name);
}

static void
var_clear(struct reader *r, const char *name)
{
	size_t i;

	for (i = 0; i < r->vars.n; i++) {
		if (strcmp(r->vars.v[i], name) == 0) {
			free(r->vars.v[i]);
			r->vars.v[i] = r->vars.v[--r->vars.n];
			return;
		}
	}
}

/* First whitespace-delimited word of S as an allocated string. */
static char *
first_word(const char *s, size_t len)
{
	size_t n = 0;

	while (n < len && !ascii_isspace((unsigned char)s[n]))
		n++;
	return xstrndup(s, n);
}

static int
cond_enabled(const struct reader *r, enum texi_cond c)
{
	int f = r->o->cond_force[c];

	if (f >= 0)
		return f;
	switch (c) {
	case COND_INFO:
		return r->o->fmt == TEXI_INFO;
	case COND_HTML:
		return r->o->fmt == TEXI_HTML;
	case COND_PLAINTEXT:
		return r->o->fmt == TEXI_PLAINTEXT;
	case COND_DOCBOOK:
		return r->o->fmt == TEXI_DOCBOOK;
	case COND_XML:
		return r->o->fmt == TEXI_XML;
	default:
		return 0;
	}
}

static const struct {
	const char *suffix;
	enum texi_cond cond;
} cond_names[] = {
	{ "info", COND_INFO }, { "html", COND_HTML },
	{ "plaintext", COND_PLAINTEXT }, { "docbook", COND_DOCBOOK },
	{ "xml", COND_XML }, { "tex", COND_TEX }, { "latex", COND_LATEX },
	{ NULL, COND_COUNT }
};

/*
 * Decides whether C opens a conditional.  Returns 0 if it does not;
 * otherwise sets *result to whether the body is active.
 */
static int
cond_test(const struct reader *r, const struct texi_cmd *c, int *result,
    int *is_set_clear)
{
	size_t i;

	*is_set_clear = 0;
	if (strcmp(c->name, "ifset") == 0 || strcmp(c->name, "ifclear") == 0) {
		char *w = first_word(c->args, c->args_len);
		int set = var_is_set(r, w);

		free(w);
		*result = c->name[2] == 's' ? set : !set;
		*is_set_clear = 1;
		return 1;
	}
	if (strncmp(c->name, "ifnot", 5) == 0) {
		for (i = 0; cond_names[i].suffix != NULL; i++)
			if (strcmp(c->name + 5, cond_names[i].suffix) == 0) {
				*result = !cond_enabled(r, cond_names[i].cond);
				return 1;
			}
		return 0;
	}
	if (strncmp(c->name, "if", 2) == 0) {
		for (i = 0; cond_names[i].suffix != NULL; i++)
			if (strcmp(c->name + 2, cond_names[i].suffix) == 0) {
				*result = cond_enabled(r, cond_names[i].cond);
				return 1;
			}
	}
	return 0;
}

/* Blocks whose body is not Texinfo source for the scanner to look at. */
static int
is_raw_block(const char *name)
{
	static const char *const raw[] = {
		"ignore", "macro", "rmacro", "verbatim", "tex", "html", "xml",
		"docbook", "latex", "direntry", NULL
	};
	size_t i;

	for (i = 0; raw[i] != NULL; i++)
		if (strcmp(raw[i], name) == 0)
			return 1;
	return 0;
}

static int
active(const struct reader *r)
{
	return r->ncond == 0 || r->cond[r->ncond - 1].active;
}

static struct texi_dirblock *
new_block(struct texi_doc *d)
{
	struct texi_dirblock *b;

	if (d->nblocks == d->blocks_cap) {
		d->blocks_cap = d->blocks_cap != 0 ? d->blocks_cap * 2 : 4;
		d->blocks = xrealloc(d->blocks,
		    d->blocks_cap * sizeof(*d->blocks));
	}
	b = &d->blocks[d->nblocks++];
	sl_init(&b->categories);
	sb_init(&b->text);
	return b;
}

/*
 * Include search order: the -P/-I directories (already ordered by the
 * caller), then the directory of the including file, then the directory
 * of the main input.
 */
static char *
find_include(const struct reader *r, const char *name, const char *cur_dir)
{
	sbuf p;
	size_t i, total;
	const char *dirs[2];
	size_t nd = 0;

	if (name[0] == '/')
		return path_exists(name) ? xstrdup(name) : NULL;
	dirs[nd++] = cur_dir;
	if (strcmp(r->main_dir, cur_dir) != 0)
		dirs[nd++] = r->main_dir;
	total = r->o->inc_dirs.n + nd;
	sb_init(&p);
	for (i = 0; i < total; i++) {
		const char *d = i < r->o->inc_dirs.n ?
		    r->o->inc_dirs.v[i] : dirs[i - r->o->inc_dirs.n];

		sb_reset(&p);
		if (strcmp(d, ".") != 0) {
			sb_puts(&p, d);
			sb_putc(&p, '/');
		}
		sb_puts(&p, name);
		if (path_exists(p.s) && !path_is_dir(p.s)) {
			char *res = xstrdup(p.s);

			sb_free(&p);
			return res;
		}
	}
	sb_free(&p);
	return NULL;
}

static void process_buffer(struct reader *r, const char *buf, size_t len,
    const char *path, int depth);

static void
do_include(struct reader *r, const struct texi_cmd *c, const char *path,
    unsigned lineno, int depth, const char *cur_dir)
{
	char *name = xstrndup(c->args, c->args_len);
	char *found;
	sbuf data;

	if (depth >= MAX_INCLUDE_DEPTH) {
		if (r->o->warn)
			msg_warn("%s:%u: @include nested too deeply", path,
			    lineno);
		free(name);
		return;
	}
	found = find_include(r, name, cur_dir);
	if (found == NULL) {
		if (r->o->warn)
			msg_warn("%s:%u: @include: could not find %s", path,
			    lineno, name);
		free(name);
		return;
	}
	sb_init(&data);
	if (read_file(found, &data) != 0) {
		if (r->o->warn)
			msg_warn("%s:%u: @include: could not read %s: %s", path,
			    lineno, found, strerror(errno));
	} else {
		process_buffer(r, data.s, data.len, found, depth + 1);
	}
	sb_free(&data);
	free(found);
	free(name);
}

static void
handle_command(struct reader *r, const struct texi_cmd *c, const char *path,
    unsigned lineno, int depth, const char *cur_dir)
{
	struct texi_doc *d = r->doc;
	char *t;

	if (strcmp(c->name, "setfilename") == 0) {
		if (d->setfilename == NULL && c->args_len > 0)
			d->setfilename = xstrndup(c->args, c->args_len);
	} else if (strcmp(c->name, "settitle") == 0) {
		if (d->settitle == NULL)
			d->settitle = texi_flatten(c->args, c->args_len);
	} else if (strcmp(c->name, "top") == 0) {
		if (d->top_title == NULL)
			d->top_title = texi_flatten(c->args, c->args_len);
	} else if (strcmp(c->name, "node") == 0) {
		size_t n = 0;

		while (n < c->args_len && c->args[n] != ',')
			n++;
		while (n > 0 && ascii_isspace((unsigned char)c->args[n - 1]))
			n--;
		t = texi_flatten(c->args, n);
		sl_push(&d->nodes, t);
		free(t);
	} else if (strcmp(c->name, "dircategory") == 0) {
		t = texi_flatten(c->args, c->args_len);
		sl_push(&r->pending_cats, t);
		free(t);
	} else if (strcmp(c->name, "set") == 0) {
		char *w = first_word(c->args, c->args_len);

		if (w[0] != '\0')
			var_set(r, w);
		free(w);
	} else if (strcmp(c->name, "clear") == 0) {
		char *w = first_word(c->args, c->args_len);

		var_clear(r, w);
		free(w);
	} else if (strcmp(c->name, "bye") == 0) {
		r->stop = 1;
	} else if (strcmp(c->name, "include") == 0) {
		do_include(r, c, path, lineno, depth, cur_dir);
	}
}

/* True if C is "@end NAME" for the given block name. */
static int
is_end_of(const struct texi_cmd *c, const char *name)
{
	size_t n = strlen(name);

	return strcmp(c->name, "end") == 0 && c->args_len >= n &&
	    strncmp(c->args, name, n) == 0 &&
	    (c->args_len == n || ascii_isspace((unsigned char)c->args[n]));
}

static void
emit_line(struct reader *r, const char *line, size_t len)
{
	sb_putn(&r->doc->expanded, line, len);
	sb_putc(&r->doc->expanded, '\n');
}

static void
process_buffer(struct reader *r, const char *buf, size_t len,
    const char *path, int depth)
{
	size_t pos = 0;
	unsigned lineno = 0;
	char *cur_dir = path_dir(path);
	char raw_name[40];
	int in_raw = 0;
	int raw_active = 0;
	struct texi_dirblock *blk = NULL;

	raw_name[0] = '\0';
	while (pos < len && !r->stop) {
		size_t eol = pos, ll;
		const char *line = buf + pos;
		struct texi_cmd c;
		int is_cmd;

		while (eol < len && buf[eol] != '\n')
			eol++;
		ll = eol - pos;
		pos = eol < len ? eol + 1 : eol;
		lineno++;
		if (ll > 0 && line[ll - 1] == '\r')
			ll--;

		is_cmd = texi_lex_line(line, ll, &c);

		if (in_raw) {
			if (is_cmd && is_end_of(&c, raw_name)) {
				in_raw = 0;
				blk = NULL;
				if (raw_active)
					emit_line(r, line, ll);
				continue;
			}
			if (raw_active) {
				emit_line(r, line, ll);
				if (blk != NULL) {
					char *t = texi_flatten(line, ll);

					sb_puts(&blk->text, t);
					sb_putc(&blk->text, '\n');
					free(t);
				}
			}
			continue;
		}

		if (is_cmd) {
			int result, sc;

			if (strcmp(c.name, "end") == 0 &&
			    strncmp(c.args, "if", 2) == 0) {
				if (r->ncond > 0)
					r->ncond--;
				continue;
			}
			if (strcmp(c.name, "else") == 0 && r->ncond > 0 &&
			    r->cond[r->ncond - 1].is_set_clear) {
				struct cond *k = &r->cond[r->ncond - 1];

				k->active = k->parent_active && !k->active;
				continue;
			}
			if (cond_test(r, &c, &result, &sc)) {
				if (r->ncond < MAX_COND) {
					int pa = active(r);
					struct cond *k = &r->cond[r->ncond++];

					k->parent_active = pa;
					k->active = pa && result;
					k->is_set_clear = sc;
				}
				continue;
			}
			if (is_raw_block(c.name)) {
				in_raw = 1;
				raw_active = active(r) &&
				    strcmp(c.name, "ignore") != 0;
				strncpy(raw_name, c.name, sizeof raw_name - 1);
				raw_name[sizeof raw_name - 1] = '\0';
				blk = NULL;
				if (raw_active) {
					emit_line(r, line, ll);
					if (strcmp(c.name, "direntry") == 0) {
						size_t i;

						blk = new_block(r->doc);
						for (i = 0; i < r->pending_cats.n; i++)
							sl_push(&blk->categories,
							    r->pending_cats.v[i]);
						sl_free(&r->pending_cats);
					}
				}
				continue;
			}
		}

		if (!active(r))
			continue;
		if (is_cmd) {
			handle_command(r, &c, path, lineno, depth, cur_dir);
			if (strcmp(c.name, "include") == 0)
				continue;	/* replaced by its contents */
		}
		emit_line(r, line, ll);
	}
	free(cur_dir);
}

int
texi_read(struct texi_doc *d, const char *path, const struct texi_opts *o)
{
	struct reader r;
	sbuf data;
	size_t i;
	int is_stdin = strcmp(path, "-") == 0;

	memset(&r, 0, sizeof r);
	r.doc = d;
	r.o = o;
	sl_init(&r.vars);
	sl_init(&r.pending_cats);

	free(d->input);
	d->input = xstrdup(path);
	sb_init(&data);
	if (is_stdin) {
		if (read_stream(stdin, &data) != 0) {
			msg_error("could not read standard input: %s",
			    strerror(errno));
			sb_free(&data);
			return -1;
		}
	} else if (read_file(path, &data) != 0) {
		msg_error("could not open %s: %s", path, strerror(errno));
		sb_free(&data);
		return -1;
	}
	for (i = 0; i < o->defs.n; i++) {
		const char *s = o->defs.v[i];
		char *w = first_word(s + 1, strlen(s + 1));

		if (s[0] == 'D')
			var_set(&r, w);
		else
			var_clear(&r, w);
		free(w);
	}
	r.main_dir = is_stdin ? xstrdup(".") : path_dir(path);
	process_buffer(&r, data.s, data.len, is_stdin ? "stdin" : path, 0);
	free(r.main_dir);
	sl_free(&r.vars);
	sl_free(&r.pending_cats);
	sb_free(&data);
	return 0;
}
