/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <stdlib.h>
#include <string.h>

#include "dirfile.h"

/* ------------------------------------------------------------------ */
/* Construction                                                       */
/* ------------------------------------------------------------------ */

void
dir_init(struct dirfile *d)
{
	memset(d, 0, sizeof *d);
	sl_init(&d->head);
	sl_init(&d->lead);
	sl_init(&d->tail);
}

static void
section_free(struct dir_section *s)
{
	size_t i;

	for (i = 0; i < s->n; i++) {
		free(s->items[i].text);
		free(s->items[i].name);
	}
	free(s->items);
	free(s->name);
}

void
dir_free(struct dirfile *d)
{
	size_t i;

	sl_free(&d->head);
	sl_free(&d->lead);
	sl_free(&d->tail);
	for (i = 0; i < d->nsec; i++)
		section_free(&d->sec[i]);
	free(d->sec);
	memset(d, 0, sizeof *d);
}

/*
 * Header written when a dir file is created.  Only the node separator, the
 * "File: dir, Node: Top" line and the "* Menu:" line are significant to Info
 * readers; the prose is texforge's own.
 */
static const char *const default_head[] = {
	"Top-level Info directory, maintained by install-info.",
	"\037",
	"File: dir,\tNode: Top\tThis is the top of the Info tree.",
	"",
	"  Each entry below names an Info manual installed on this system.",
	"  Select an entry to read that manual.",
	"",
	"* Menu:",
	NULL
};

void
dir_set_default(struct dirfile *d)
{
	size_t i;

	dir_free(d);
	dir_init(d);
	for (i = 0; default_head[i] != NULL; i++)
		sl_push(&d->head, default_head[i]);
	sl_push(&d->lead, "");
}

/* ------------------------------------------------------------------ */
/* Items and sections                                                 */
/* ------------------------------------------------------------------ */

char *
dir_entry_name(const char *text)
{
	const char *p = text;
	const char *colon;

	if (*p != '*')
		return NULL;
	p++;
	while (*p == ' ' || *p == '\t')
		p++;
	colon = p;
	while (*colon != '\0' && *colon != ':' && *colon != '\n')
		colon++;
	if (*colon != ':')
		return NULL;
	return xstrndup(p, (size_t)(colon - p));
}

static void
section_insert(struct dir_section *s, size_t at, const char *text,
    int is_entry)
{
	if (s->n == s->cap) {
		s->cap = s->cap != 0 ? s->cap * 2 : 8;
		s->items = xrealloc(s->items, s->cap * sizeof(*s->items));
	}
	memmove(&s->items[at + 1], &s->items[at],
	    (s->n - at) * sizeof(*s->items));
	s->items[at].text = xstrdup(text);
	s->items[at].name = is_entry ? dir_entry_name(text) : NULL;
	s->items[at].fresh = 0;
	s->n++;
}

static void
section_delete(struct dir_section *s, size_t at)
{
	free(s->items[at].text);
	free(s->items[at].name);
	memmove(&s->items[at], &s->items[at + 1],
	    (s->n - at - 1) * sizeof(*s->items));
	s->n--;
}

static int
item_is_blank(const struct dir_item *it)
{
	return it->name == NULL && it->text[0] == '\0';
}

/* Index just after the last item that is not a blank line. */
static size_t
section_end(const struct dir_section *s)
{
	size_t e = s->n;

	while (e > 0 && item_is_blank(&s->items[e - 1]))
		e--;
	return e;
}

static struct dir_section *
dir_new_section_slot(struct dirfile *d, size_t at, const char *name)
{
	struct dir_section *s;

	if (d->nsec == d->sec_cap) {
		d->sec_cap = d->sec_cap != 0 ? d->sec_cap * 2 : 8;
		d->sec = xrealloc(d->sec, d->sec_cap * sizeof(*d->sec));
	}
	memmove(&d->sec[at + 1], &d->sec[at],
	    (d->nsec - at) * sizeof(*d->sec));
	d->nsec++;
	s = &d->sec[at];
	memset(s, 0, sizeof *s);
	s->name = xstrdup(name);
	return s;
}

struct dir_section *
dir_find_section(struct dirfile *d, const char *name)
{
	size_t i;

	for (i = 0; i < d->nsec; i++)
		if (strcmp(d->sec[i].name, name) == 0)
			return &d->sec[i];
	return NULL;
}

struct dir_section *
dir_add_section(struct dirfile *d, const char *name)
{
	size_t at = d->nsec, i;
	struct dir_section *s;

	for (i = 0; i < d->nsec; i++) {
		if (ascii_casecmp(d->sec[i].name, name) > 0) {
			at = i;
			break;
		}
	}
	if (at == d->nsec) {
		/* Appended: the previous last section needs a separator. */
		if (d->nsec > 0) {
			struct dir_section *last = &d->sec[d->nsec - 1];

			if (last->n == 0 || !item_is_blank(&last->items[last->n - 1]))
				section_insert(last, last->n, "", 0);
		}
		return dir_new_section_slot(d, at, name);
	}
	s = dir_new_section_slot(d, at, name);
	section_insert(s, 0, "", 0);
	return s;
}

/* Entries of a fresh section: insertion sort by name, stable. */
static void
add_sorted(struct dir_section *sec, char *const *entries, size_t n)
{
	size_t k, i;

	for (k = 0; k < n; k++) {
		char *nm = dir_entry_name(entries[k]);
		size_t end = section_end(sec);
		size_t at = end;

		for (i = 0; i < end; i++) {
			if (nm != NULL && sec->items[i].name != NULL &&
			    strcmp(sec->items[i].name, nm) > 0) {
				at = i;
				break;
			}
		}
		section_insert(sec, at, entries[k], 1);
		free(nm);
	}
}

void
dir_add_entries(struct dir_section *sec, char *const *entries, size_t n,
    int keep_old, int is_new)
{
	size_t k, i, anchor;
	char **names;

	if (is_new) {
		add_sorted(sec, entries, n);
		return;
	}
	names = xmalloc((n != 0 ? n : 1) * sizeof(*names));
	int *skip = xmalloc((n != 0 ? n : 1) * sizeof(*skip));

	for (k = 0; k < n; k++) {
		names[k] = dir_entry_name(entries[k]);
		skip[k] = 0;
		if (names[k] == NULL)
			continue;
		for (i = 0; i < sec->n; i++) {
			if (sec->items[i].name != NULL &&
			    strcmp(sec->items[i].name, names[k]) == 0) {
				if (keep_old) {
					skip[k] = 1;
					break;
				}
				section_delete(sec, i);
				i--;
			}
		}
	}
	anchor = section_end(sec);
	for (k = n; k > 0; k--) {
		size_t at = k - 1;

		if (skip[at])
			continue;
		if (names[at] != NULL) {
			for (i = 0; i < sec->n; i++) {
				if (sec->items[i].name != NULL &&
				    !sec->items[i].fresh &&
				    strcmp(sec->items[i].name, names[at]) > 0) {
					anchor = i;
					break;
				}
			}
		}
		section_insert(sec, anchor, entries[at], 1);
		sec->items[anchor].fresh = 1;
		anchor++;
	}
	for (i = 0; i < sec->n; i++)
		sec->items[i].fresh = 0;
	for (k = 0; k < n; k++)
		free(names[k]);
	free(names);
	free(skip);
}

/* ------------------------------------------------------------------ */
/* Parsing and output                                                 */
/* ------------------------------------------------------------------ */

static int
is_header_line(const char *l)
{
	return l[0] != '\0' && l[0] != '*' && l[0] != ' ' && l[0] != '\t' &&
	    l[0] != '\037';
}

void
dir_parse(struct dirfile *d, const char *text, size_t len)
{
	strlist lines;
	size_t pos = 0, i, menu = (size_t)-1, tail_start;
	struct dir_section *cur = NULL;

	sl_init(&lines);
	while (pos < len) {
		size_t eol = pos;
		char *l;

		while (eol < len && text[eol] != '\n')
			eol++;
		l = xstrndup(text + pos, eol - pos);
		sl_push(&lines, l);
		free(l);
		pos = eol < len ? eol + 1 : eol;
	}
	for (i = 0; i < lines.n; i++) {
		if (strncmp(lines.v[i], "* Menu:", 7) == 0) {
			menu = i;
			break;
		}
	}
	if (menu == (size_t)-1) {
		dir_set_default(d);
		sl_free(&lines);
		return;
	}
	dir_free(d);
	dir_init(d);
	for (i = 0; i <= menu; i++)
		sl_push(&d->head, lines.v[i]);
	tail_start = lines.n;
	for (i = menu + 1; i < lines.n; i++) {
		if (lines.v[i][0] == '\037') {
			tail_start = i;
			break;
		}
	}
	for (i = menu + 1; i < tail_start; i++) {
		const char *l = lines.v[i];

		if (is_header_line(l)) {
			cur = dir_new_section_slot(d, d->nsec, l);
			continue;
		}
		if (cur == NULL) {
			sl_push(&d->lead, l);
			continue;
		}
		if (l[0] == '*') {
			section_insert(cur, cur->n, l, 1);
		} else if ((l[0] == ' ' || l[0] == '\t') && cur->n > 0 &&
		    cur->items[cur->n - 1].name != NULL) {
			struct dir_item *it = &cur->items[cur->n - 1];
			size_t a = strlen(it->text), b = strlen(l);

			it->text = xrealloc(it->text, a + b + 2);
			it->text[a] = '\n';
			memcpy(it->text + a + 1, l, b + 1);
		} else {
			section_insert(cur, cur->n, l, 0);
		}
	}
	for (i = tail_start; i < lines.n; i++)
		sl_push(&d->tail, lines.v[i]);
	sl_free(&lines);
}

static void
put_line(sbuf *out, const char *l)
{
	sb_puts(out, l);
	sb_putc(out, '\n');
}

void
dir_serialize(const struct dirfile *d, sbuf *out)
{
	size_t i, j;

	for (i = 0; i < d->head.n; i++)
		put_line(out, d->head.v[i]);
	for (i = 0; i < d->lead.n; i++)
		put_line(out, d->lead.v[i]);
	for (i = 0; i < d->nsec; i++) {
		put_line(out, d->sec[i].name);
		for (j = 0; j < d->sec[i].n; j++)
			put_line(out, d->sec[i].items[j].text);
	}
	for (i = 0; i < d->tail.n; i++)
		put_line(out, d->tail.v[i]);
}

/* ------------------------------------------------------------------ */
/* Removal                                                            */
/* ------------------------------------------------------------------ */

char *
dir_info_key(const char *path)
{
	static const char *const sfx[] = { ".gz", ".bz2", ".xz", ".lzma", NULL };
	char *k = xstrdup(path_base(path));
	size_t n, i;

	n = strlen(k);
	for (i = 0; sfx[i] != NULL; i++) {
		size_t m = strlen(sfx[i]);

		if (n > m && strcmp(k + n - m, sfx[i]) == 0) {
			k[n - m] = '\0';
			n -= m;
			break;
		}
	}
	if (n > 5 && strcmp(k + n - 5, ".info") == 0)
		k[n - 5] = '\0';
	return k;
}

/* The "(file)" part of an entry, allocated; NULL if there is none. */
static char *
entry_target(const char *text)
{
	const char *p = strchr(text, ':');
	const char *close;

	if (p == NULL)
		return NULL;
	p++;
	while (*p == ' ' || *p == '\t' || *p == '\n')
		p++;
	if (*p != '(')
		return NULL;
	close = strchr(p, ')');
	if (close == NULL)
		return NULL;
	return xstrndup(p + 1, (size_t)(close - p - 1));
}

size_t
dir_remove_file(struct dirfile *d, const char *key, const char *basename,
    int exact, int keep_old)
{
	size_t removed = 0, s, i;

	for (s = 0; s < d->nsec; s++) {
		struct dir_section *sec = &d->sec[s];
		size_t before = removed;
		int entries_left = 0;

		for (i = 0; i < sec->n; i++) {
			char *tg;
			int match = 0;

			if (sec->items[i].name == NULL)
				continue;
			tg = entry_target(sec->items[i].text);
			if (tg != NULL) {
				if (exact) {
					match = strcmp(path_base(tg), basename) == 0;
				} else {
					char *tk = dir_info_key(tg);

					match = strcmp(tk, key) == 0;
					free(tk);
				}
			}
			free(tg);
			if (match) {
				section_delete(sec, i);
				i--;
				removed++;
			}
		}
		for (i = 0; i < sec->n; i++)
			if (sec->items[i].name != NULL)
				entries_left = 1;
		if (removed != before && !entries_left && !keep_old) {
			section_free(sec);
			memmove(&d->sec[s], &d->sec[s + 1],
			    (d->nsec - s - 1) * sizeof(*d->sec));
			d->nsec--;
			s--;
		}
	}
	return removed;
}

/* ------------------------------------------------------------------ */
/* Entry formatting                                                   */
/* ------------------------------------------------------------------ */

static void
trim_into(sbuf *dst, const char *s, size_t n)
{
	while (n > 0 && ascii_isspace((unsigned char)*s)) {
		s++;
		n--;
	}
	while (n > 0 && ascii_isspace((unsigned char)s[n - 1]))
		n--;
	sb_putn(dst, s, n);
}

/*
 * Wraps TEXT: the first line may hold FIRST_AVAIL characters, later lines
 * hold WIDTH characters of text and are indented by INDENT spaces.  Every
 * line that is followed by another keeps the space it was broken at.
 */
static void
wrap_text(sbuf *out, const char *text, int first_avail, int indent, int width)
{
	const char *s = text;
	int avail = first_avail;

	for (;;) {
		size_t rem = strlen(s);
		size_t k;
		int found = 0;

		if (avail < 1)
			avail = 1;
		if (rem <= (size_t)avail) {
			sb_puts(out, s);
			return;
		}
		for (k = (size_t)avail; k > 0; k--) {
			if (s[k] == ' ') {
				found = 1;
				break;
			}
		}
		if (!found) {
			for (k = (size_t)avail + 1; k < rem; k++)
				if (s[k] == ' ')
					break;
			if (k >= rem) {
				sb_puts(out, s);
				return;
			}
		}
		sb_putn(out, s, k);
		sb_puts(out, " \n");
		s += k;
		while (*s == ' ')
			s++;
		{
			int j;

			for (j = 0; j < indent; j++)
				sb_putc(out, ' ');
		}
		avail = width;
		if (*s == '\0')
			return;
	}
}

char *
dir_format_entry(const char *raw, const struct format_opts *fo)
{
	sbuf out, head, desc;
	const char *nl, *colon, *p, *rest;
	size_t headlen, i, first_len;
	int prefix, indent, limit;

	if (fo->no_indent)
		return xstrdup(raw);
	nl = strchr(raw, '\n');
	first_len = nl != NULL ? (size_t)(nl - raw) : strlen(raw);
	colon = memchr(raw, ':', first_len);
	if (colon == NULL || (size_t)(colon - raw) + 1 >= first_len + 0 ||
	    colon[1] == ':')
		return xstrdup(raw);

	/* The head ends at the first period followed by space or end. */
	headlen = first_len;
	for (p = colon + 1; p < raw + first_len; p++) {
		if (*p == '.' && (p + 1 == raw + first_len ||
		    ascii_isspace((unsigned char)p[1]))) {
			headlen = (size_t)(p - raw) + 1;
			break;
		}
	}
	sb_init(&head);
	sb_putn(&head, raw, headlen);
	while (head.len > 0 && ascii_isspace((unsigned char)head.s[head.len - 1]))
		head.s[--head.len] = '\0';

	sb_init(&desc);
	trim_into(&desc, raw + headlen, first_len - headlen);
	rest = nl;
	while (rest != NULL) {
		const char *eol;
		sbuf piece;

		rest++;
		eol = strchr(rest, '\n');
		sb_init(&piece);
		trim_into(&piece, rest, eol != NULL ? (size_t)(eol - rest) :
		    strlen(rest));
		if (piece.len > 0) {
			if (desc.len > 0) {
				if (desc.s[desc.len - 1] == '.')
					sb_putc(&desc, ' ');
				sb_putc(&desc, ' ');
			}
			sb_putn(&desc, piece.s, piece.len);
		}
		sb_free(&piece);
		rest = eol;
	}

	sb_init(&out);
	sb_putn(&out, head.s, head.len);
	if (desc.len == 0) {
		sb_free(&desc);
		sb_free(&head);
		return out.s;
	}
	prefix = fo->calign - 1;
	indent = fo->align - 1;
	limit = fo->maxwidth - 1;
	if ((int)head.len < prefix) {
		for (i = head.len; i < (size_t)prefix; i++)
			sb_putc(&out, ' ');
	} else {
		sb_putc(&out, '\n');
		for (i = 0; i < (size_t)prefix; i++)
			sb_putc(&out, ' ');
	}
	wrap_text(&out, desc.s, limit - prefix, indent, limit);
	sb_free(&desc);
	sb_free(&head);
	return out.s;
}
