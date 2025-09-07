/* SPDX-License-Identifier: 0BSD */
/*
 * install-info: add entries to, or remove entries from, an Info "dir"
 * file.  Behaviour follows the observable behaviour of the reference tool
 * for the common cases; see docs/design.rst.
 */
#include "posix.h"

#include <errno.h>
#include <regex.h>
#include <stdlib.h>
#include <string.h>

#include "dirfile.h"
#include "util.h"
#include "version.h"

struct opts {
	int add_once;
	int calign;
	int align;
	int maxwidth;
	int debug;
	int remove;
	int remove_exactly;
	int test;
	int keep_old;
	int quiet;
	int no_indent;
	int two_arg;			/* "--section R SEC" forms seen */
	const char *defsection;
	const char *name;
	const char *description;
	const char *dir_file;
	const char *info_file;
	char *info_dir_path;		/* owned, from --info-dir */
	const char *regex;
	strlist entries;
	strlist sections;		/* explicit --section values */
	strlist fallback_sections;	/* second argument of --section R SEC */
	strlist positional;
};

enum argkind { A_NONE, A_REQ };

struct optdef {
	const char *name;
	enum argkind arg;
};

static const struct optdef optdefs[] = {
	{ "add-once", A_NONE }, { "align", A_REQ }, { "calign", A_REQ },
	{ "debug", A_NONE }, { "delete", A_NONE }, { "defsection", A_REQ },
	{ "description", A_REQ }, { "dir-file", A_REQ }, { "dry-run", A_NONE },
	{ "entry", A_REQ }, { "help", A_NONE }, { "info-dir", A_REQ },
	{ "info-file", A_REQ }, { "item", A_REQ }, { "keep-old", A_NONE },
	{ "maxwidth", A_REQ }, { "max-width", A_REQ }, { "menuentry", A_REQ },
	{ "name", A_REQ }, { "no-indent", A_NONE }, { "quiet", A_NONE },
	{ "regex", A_REQ }, { "remove", A_NONE }, { "remove-exactly", A_NONE },
	{ "section", A_REQ }, { "silent", A_NONE }, { "test", A_NONE },
	{ "version", A_NONE },
};

#define NOPTDEFS (sizeof optdefs / sizeof optdefs[0])

static void
print_help(void)
{
	printf(
"Usage: install-info [OPTION]... [INFO-FILE [DIR-FILE]]\n"
"\n"
"Add or remove entries for INFO-FILE in the Info directory file DIR-FILE.\n"
"INFO-FILE and DIR-FILE are required unless --info-file or --dir-file\n"
"(or --info-dir) is given.\n"
"\n"
"Options:\n"
"  --add-once          add to the first matching section only.\n"
"  --align=COL         column where wrapped description lines start.\n"
"  --calign=COL        column where descriptions start.\n"
"  --debug             report what is being done.\n"
"  --defsection=TEXT   accepted; the default section stays Miscellaneous.\n"
"  --delete, --remove  delete the entries of INFO-FILE from DIR-FILE.\n"
"  --description=TEXT  description of the entry; used with --name.\n"
"  --dir-file=NAME     name of the directory file.\n"
"  --entry=TEXT, --item=TEXT  add TEXT as an entry; may be repeated.\n"
"  --info-dir=DIR      same as --dir-file=DIR/dir.\n"
"  --info-file=FILE    name of the Info file.\n"
"  --keep-old          do not replace entries or remove empty sections.\n"
"  --max-width=COL     wrap descriptions at column COL.\n"
"  --name=TEXT, --menuentry=TEXT  name of the entry; used with --description.\n"
"  --no-indent         insert entries without reformatting them.\n"
"  --quiet, --silent   suppress warnings.\n"
"  --regex=R           add to all sections that match R (ignoring case).\n"
"  --remove-exactly    remove only entries whose file name matches exactly.\n"
"  --section=SEC       put entries in section SEC; may be repeated.\n"
"  --section R SEC     same as --regex=R --section=SEC --add-once.\n"
"  --test, --dry-run   do not update DIR-FILE.\n"
"  --help, --version\n");
}

static void
print_version(void)
{
	printf("%s\n\n", TEXFORGE_VERSION_FIRST_LINE("install-info"));
	printf("texforge %s is a stand-in for the Texinfo tools.\n",
	    TEXFORGE_VERSION);
	printf("License 0BSD: <https://spdx.org/licenses/0BSD.html>.\n");
}

static const struct optdef *
find_opt(const char *name, size_t n)
{
	const struct optdef *found = NULL;
	size_t i;
	int ambiguous = 0;

	for (i = 0; i < NOPTDEFS; i++) {
		if (strncmp(optdefs[i].name, name, n) != 0)
			continue;
		if (optdefs[i].name[n] == '\0')
			return &optdefs[i];
		if (found != NULL && found->arg == optdefs[i].arg)
			ambiguous = ambiguous || strcmp(found->name,
			    optdefs[i].name) != 0;
		found = &optdefs[i];
	}
	/* "--max" is the one benign ambiguity: both spellings are equal. */
	if (ambiguous && strncmp(name, "max", n) == 0 && n >= 3)
		return find_opt("maxwidth", 8);
	return ambiguous ? NULL : found;
}

static int
to_int(const char *s, int dflt)
{
	char *end;
	long v = strtol(s, &end, 10);

	if (end == s || v < 0 || v > 10000)
		return dflt;
	return (int)v;
}

/*
 * Counts operands in ARGV[FROM..]: arguments that do not start with '-'
 * and are not the value of an option that takes one.  Also reports, via
 * *HAS_INFO and *HAS_DIR, whether options name the Info file or the
 * directory file.
 */
static int
count_operands(int argc, char **argv, int from, int *has_info, int *has_dir)
{
	int i, n = 0;

	for (i = from; i < argc; i++) {
		const char *a = argv[i];

		if (strcmp(a, "--") == 0) {
			n += argc - i - 1;
			break;
		}
		if (a[0] == '-' && a[1] == '-') {
			const char *eq = strchr(a + 2, '=');
			const struct optdef *od = find_opt(a + 2, eq != NULL ?
			    (size_t)(eq - a - 2) : strlen(a + 2));

			if (od != NULL && strcmp(od->name, "info-file") == 0)
				*has_info = 1;
			if (od != NULL && (strcmp(od->name, "dir-file") == 0 ||
			    strcmp(od->name, "info-dir") == 0))
				*has_dir = 1;
			if (od != NULL && od->arg == A_REQ && eq == NULL)
				i++;
			continue;
		}
		if (a[0] == '-' && a[1] != '\0')
			continue;
		n++;
	}
	return n;
}

/* Returns -1 to continue, otherwise the exit status. */
static int
parse_args(struct opts *o, int argc, char **argv)
{
	int i;

	for (i = 1; i < argc; i++) {
		const char *a = argv[i];
		const struct optdef *od;
		const char *val = NULL;
		const char *eq;
		const char *name;

		if (strcmp(a, "--") == 0) {
			for (i++; i < argc; i++)
				sl_push(&o->positional, argv[i]);
			break;
		}
		if (a[0] != '-' || a[1] == '\0') {
			sl_push(&o->positional, a);
			continue;
		}
		if (a[1] != '-') {
			msg_error("unrecognized option '%s'", a);
			fprintf(stderr, "\tTry `install-info --help' for a "
			    "complete list of options.\n");
			return 1;
		}
		eq = strchr(a + 2, '=');
		od = find_opt(a + 2, eq != NULL ? (size_t)(eq - a - 2) :
		    strlen(a + 2));
		if (od == NULL) {
			msg_error("unrecognized option '%s'", a);
			fprintf(stderr, "\tTry `install-info --help' for a "
			    "complete list of options.\n");
			return 1;
		}
		name = od->name;
		if (od->arg == A_REQ) {
			if (eq != NULL) {
				val = eq + 1;
			} else if (i + 1 < argc) {
				val = argv[++i];
			} else {
				msg_error("option '--%s' requires an argument",
				    name);
				return 1;
			}
		}
		if (strcmp(name, "add-once") == 0) {
			o->add_once = 1;
		} else if (strcmp(name, "align") == 0) {
			o->align = to_int(val, o->align);
		} else if (strcmp(name, "calign") == 0) {
			o->calign = to_int(val, o->calign);
		} else if (strcmp(name, "debug") == 0) {
			o->debug = 1;
		} else if (strcmp(name, "delete") == 0 ||
		    strcmp(name, "remove") == 0) {
			o->remove = 1;
		} else if (strcmp(name, "remove-exactly") == 0) {
			o->remove = 1;
			o->remove_exactly = 1;
		} else if (strcmp(name, "defsection") == 0) {
			o->defsection = val;
		} else if (strcmp(name, "description") == 0) {
			o->description = val;
		} else if (strcmp(name, "dir-file") == 0) {
			o->dir_file = val;
		} else if (strcmp(name, "dry-run") == 0 ||
		    strcmp(name, "test") == 0) {
			o->test = 1;
		} else if (strcmp(name, "entry") == 0 ||
		    strcmp(name, "item") == 0) {
			sl_push(&o->entries, val);
		} else if (strcmp(name, "help") == 0) {
			print_help();
			return 0;
		} else if (strcmp(name, "version") == 0) {
			print_version();
			return 0;
		} else if (strcmp(name, "info-dir") == 0) {
			free(o->info_dir_path);
			o->info_dir_path = xmalloc(strlen(val) + 5);
			strcpy(o->info_dir_path, val);
			strcat(o->info_dir_path, "/dir");
		} else if (strcmp(name, "info-file") == 0) {
			o->info_file = val;
		} else if (strcmp(name, "keep-old") == 0) {
			o->keep_old = 1;
		} else if (strcmp(name, "maxwidth") == 0 ||
		    strcmp(name, "max-width") == 0) {
			o->maxwidth = to_int(val, o->maxwidth);
		} else if (strcmp(name, "menuentry") == 0 ||
		    strcmp(name, "name") == 0) {
			o->name = val;
		} else if (strcmp(name, "no-indent") == 0) {
			o->no_indent = 1;
		} else if (strcmp(name, "quiet") == 0 ||
		    strcmp(name, "silent") == 0) {
			o->quiet = 1;
		} else if (strcmp(name, "regex") == 0) {
			o->regex = val;
		} else if (strcmp(name, "section") == 0) {
			/*
			 * "--section R SEC" takes two arguments.  It is used
			 * when the command line holds more operands than the
			 * other options leave to be filled.
			 */
			int has_info = 0, has_dir = 0;
			int total = count_operands(argc, argv, 1, &has_info,
			    &has_dir);
			int needed = (has_info ? 0 : 1) + (has_dir ? 0 : 1);

			if (eq == NULL && total - needed - o->two_arg > 0 &&
			    i + 1 < argc && argv[i + 1][0] != '-') {
				o->two_arg++;
				o->regex = val;
				sl_push(&o->fallback_sections, argv[++i]);
				o->add_once = 1;
			} else {
				sl_push(&o->sections, val);
			}
		}
	}
	return -1;
}

/* ------------------------------------------------------------------ */
/* Reading the Info file                                              */
/* ------------------------------------------------------------------ */

static char *
shell_quote(const char *s)
{
	sbuf b;
	const char *p;

	sb_init(&b);
	sb_putc(&b, '\'');
	for (p = s; *p != '\0'; p++) {
		if (*p == '\'')
			sb_puts(&b, "'\\''");
		else
			sb_putc(&b, *p);
	}
	sb_putc(&b, '\'');
	return b.s;
}

static const char *
decompressor(const char *path)
{
	size_t n = strlen(path);

	if (n > 3 && strcmp(path + n - 3, ".gz") == 0)
		return "gzip -dc";
	if (n > 4 && strcmp(path + n - 4, ".bz2") == 0)
		return "bzip2 -dc";
	if (n > 3 && strcmp(path + n - 3, ".xz") == 0)
		return "xz -dc";
	if (n > 5 && strcmp(path + n - 5, ".lzma") == 0)
		return "xz -dc";
	return NULL;
}

/* Reads PATH, decompressing by suffix.  0 on success, -1 with errno. */
static int
read_info(const char *path, sbuf *out)
{
	const char *cmd = decompressor(path);
	FILE *fp;
	int rc, saved;

	if (cmd == NULL)
		return read_file(path, out);
	if (!path_exists(path)) {
		errno = ENOENT;
		return -1;
	}
	{
		sbuf c;
		char *q = shell_quote(path);

		sb_init(&c);
		sb_printf(&c, "%s < %s", cmd, q);
		fp = popen(c.s, "r");
		free(q);
		sb_free(&c);
	}
	if (fp == NULL)
		return -1;
	rc = read_stream(fp, out);
	saved = errno;
	if (pclose(fp) != 0 && rc == 0) {
		rc = -1;
		saved = EIO;
	}
	errno = saved;
	return rc;
}

/* Tries PATH, then PATH with a compression suffix appended. */
static int
read_info_search(const char *path, sbuf *out)
{
	static const char *const sfx[] = { ".gz", ".bz2", ".xz", NULL };
	size_t i;
	int rc = read_info(path, out);

	if (rc == 0 || errno != ENOENT)
		return rc;
	for (i = 0; sfx[i] != NULL; i++) {
		sbuf p;

		sb_init(&p);
		sb_puts(&p, path);
		sb_puts(&p, sfx[i]);
		sb_reset(out);
		rc = read_info(p.s, out);
		sb_free(&p);
		if (rc == 0)
			return 0;
	}
	errno = ENOENT;
	return -1;
}

struct info_block {
	strlist sections;	/* sections that apply to the entries */
	strlist entries;	/* entry texts */
};

struct info_data {
	struct info_block *blocks;
	size_t n, cap;
	strlist dangling;	/* section lines that no block used */
};

static void
info_data_free(struct info_data *id)
{
	size_t i;

	for (i = 0; i < id->n; i++) {
		sl_free(&id->blocks[i].sections);
		sl_free(&id->blocks[i].entries);
	}
	free(id->blocks);
	sl_free(&id->dangling);
}

static char *
trimmed(const char *s, size_t n)
{
	while (n > 0 && ascii_isspace((unsigned char)*s)) {
		s++;
		n--;
	}
	while (n > 0 && ascii_isspace((unsigned char)s[n - 1]))
		n--;
	return xstrndup(s, n);
}

/* Splits an entry body into entries: '*' starts one, indentation continues. */
static void
split_entries(strlist *out, const char *text)
{
	const char *p = text;
	sbuf cur;
	int have = 0;

	sb_init(&cur);
	while (*p != '\0') {
		const char *eol = strchr(p, '\n');
		size_t ll = eol != NULL ? (size_t)(eol - p) : strlen(p);

		if (ll > 0 && p[0] == '*') {
			if (have)
				sl_push(out, cur.s);
			sb_reset(&cur);
			sb_putn(&cur, p, ll);
			have = 1;
		} else if (have && ll > 0 && (p[0] == ' ' || p[0] == '\t')) {
			sb_putc(&cur, '\n');
			sb_putn(&cur, p, ll);
		}
		p = eol != NULL ? eol + 1 : p + ll;
	}
	if (have)
		sl_push(out, cur.s);
	sb_free(&cur);
}

static void
parse_info(struct info_data *id, const char *text, size_t len)
{
	strlist pending;
	strlist last_sections;
	size_t pos = 0;

	sl_init(&pending);
	sl_init(&last_sections);
	memset(id, 0, sizeof *id);
	sl_init(&id->dangling);
	while (pos < len) {
		size_t eol = pos;
		size_t ll;
		const char *l = text + pos;

		while (eol < len && text[eol] != '\n')
			eol++;
		ll = eol - pos;
		pos = eol < len ? eol + 1 : eol;
		if (ll > 0 && l[0] == '\037')
			break;
		if (ll >= 16 && strncmp(l, "INFO-DIR-SECTION", 16) == 0) {
			char *t = trimmed(l + 16, ll - 16);

			sl_push(&pending, t);
			free(t);
		} else if (ll >= 20 &&
		    strncmp(l, "START-INFO-DIR-ENTRY", 20) == 0) {
			sbuf body;
			struct info_block *b;
			size_t i;

			sb_init(&body);
			while (pos < len) {
				size_t e2 = pos;
				const char *l2 = text + pos;
				size_t ll2;

				while (e2 < len && text[e2] != '\n')
					e2++;
				ll2 = e2 - pos;
				pos = e2 < len ? e2 + 1 : e2;
				if (ll2 >= 18 && strncmp(l2,
				    "END-INFO-DIR-ENTRY", 18) == 0)
					break;
				sb_putn(&body, l2, ll2);
				sb_putc(&body, '\n');
			}
			if (id->n == id->cap) {
				id->cap = id->cap != 0 ? id->cap * 2 : 4;
				id->blocks = xrealloc(id->blocks,
				    id->cap * sizeof(*id->blocks));
			}
			b = &id->blocks[id->n++];
			sl_init(&b->sections);
			sl_init(&b->entries);
			if (pending.n > 0) {
				sl_free(&last_sections);
				sl_init(&last_sections);
				for (i = 0; i < pending.n; i++) {
					sl_push(&b->sections, pending.v[i]);
					sl_push(&last_sections, pending.v[i]);
				}
				sl_free(&pending);
				sl_init(&pending);
			} else {
				for (i = 0; i < last_sections.n; i++)
					sl_push(&b->sections,
					    last_sections.v[i]);
			}
			split_entries(&b->entries, body.s);
			sb_free(&body);
		}
	}
	{
		size_t i;

		for (i = 0; i < pending.n; i++)
			sl_push(&id->dangling, pending.v[i]);
	}
	sl_free(&pending);
	sl_free(&last_sections);
}

/* ------------------------------------------------------------------ */
/* Main                                                               */
/* ------------------------------------------------------------------ */

static int
has_node_separator(const sbuf *b)
{
	size_t i;

	for (i = 0; i < b->len; i++)
		if (b->s[i] == '\037')
			return 1;
	return 0;
}

static void
warnq(const struct opts *o, const char *fmt, const char *arg)
{
	if (o->quiet)
		return;
	fflush(stdout);
	fprintf(stderr, "install-info: warning: ");
	fprintf(stderr, fmt, arg);
	fputc('\n', stderr);
}

static int
write_dir(const char *path, const sbuf *data)
{
	FILE *fp = fopen(path, "w");

	if (fp == NULL)
		return -1;
	if (fwrite(data->s, 1, data->len, fp) != data->len) {
		fclose(fp);
		return -1;
	}
	return fclose(fp) == 0 ? 0 : -1;
}

/* Adds one group of entries to the sections it applies to. */
static void
install_entries(struct dirfile *d, const struct opts *o, strlist *sections,
    const strlist *entries_raw)
{
	struct format_opts fo;
	size_t i, k;
	strlist targets;
	char **fmt;

	fo.calign = o->calign;
	fo.align = o->align;
	fo.maxwidth = o->maxwidth;
	fo.no_indent = o->no_indent;
	fmt = xmalloc((entries_raw->n + 1) * sizeof(*fmt));
	for (i = 0; i < entries_raw->n; i++)
		fmt[i] = dir_format_entry(entries_raw->v[i], &fo);

	sl_init(&targets);
	if (o->regex != NULL) {
		regex_t re;

		if (regcomp(&re, o->regex, REG_ICASE | REG_NOSUB) == 0) {
			for (k = 0; k < d->nsec; k++)
				if (regexec(&re, d->sec[k].name, 0, NULL, 0) == 0)
					sl_push(&targets, d->sec[k].name);
			regfree(&re);
		}
		if (targets.n > 0) {
			if (o->add_once)
				sl_truncate(&targets, 1);
		} else {
			for (i = 0; i < o->fallback_sections.n; i++)
				sl_push(&targets, o->fallback_sections.v[i]);
		}
	}
	for (i = 0; i < o->sections.n; i++)
		sl_push(&targets, o->sections.v[i]);
	if (targets.n == 0)
		for (i = 0; i < sections->n; i++)
			sl_push(&targets, sections->v[i]);
	/*
	 * The reference tool ignores --defsection (observed with 7.2), so the
	 * default section is always "Miscellaneous".  The option is accepted.
	 */
	if (targets.n == 0)
		sl_push(&targets, "Miscellaneous");
	if (o->add_once && targets.n > 1)
		sl_truncate(&targets, 1);

	for (k = 0; k < targets.n; k++) {
		struct dir_section *s = dir_find_section(d, targets.v[k]);
		int is_new = s == NULL;

		if (is_new)
			s = dir_add_section(d, targets.v[k]);
		dir_add_entries(s, fmt, entries_raw->n, o->keep_old, is_new);
	}
	sl_free(&targets);
	for (i = 0; i < entries_raw->n; i++)
		free(fmt[i]);
	free(fmt);
}

int
main(int argc, char **argv)
{
	struct opts o;
	struct dirfile d;
	sbuf dirtext, infotext, outtext;
	const char *info_path, *dir_path;
	int rc = 0, r;
	int dir_existed = 0;

	msg_set_prog("install-info");
	memset(&o, 0, sizeof o);
	o.calign = 33;
	o.align = 35;
	o.maxwidth = 79;
	sl_init(&o.entries);
	sl_init(&o.sections);
	sl_init(&o.fallback_sections);
	sl_init(&o.positional);
	dir_init(&d);
	sb_init(&dirtext);
	sb_init(&infotext);
	sb_init(&outtext);

	r = parse_args(&o, argc, argv);
	if (r >= 0) {
		rc = fflush(stdout) == 0 ? r : 1;
		goto done;
	}

	{
		size_t pi = 0;

		info_path = o.info_file;
		dir_path = o.dir_file != NULL ? o.dir_file : o.info_dir_path;
		if (info_path == NULL && pi < o.positional.n)
			info_path = o.positional.v[pi++];
		if (dir_path == NULL && pi < o.positional.n)
			dir_path = o.positional.v[pi++];
	}
	if (info_path == NULL) {
		msg_error("No input file specified; try --help for more "
		    "information.");
		rc = 1;
		goto done;
	}
	if (dir_path == NULL) {
		msg_error("No dir file specified; try --help for more "
		    "information.");
		rc = 1;
		goto done;
	}

	/* Read the existing directory file, if any. */
	if (o.debug)
		printf("debug: reading dir file %s\n", dir_path);
	if (read_file(dir_path, &dirtext) == 0 && dirtext.len > 0) {
		dir_existed = 1;
		dir_parse(&d, dirtext.s, dirtext.len);
	} else if (path_is_dir(dir_path) ||
	    (path_exists(dir_path) && dirtext.len == 0 && !o.remove)) {
		if (path_is_dir(dir_path)) {
			msg_error("%s: empty file", dir_path);
			rc = 1;
			goto done;
		}
		dir_set_default(&d);
	} else if (!path_exists(dir_path)) {
		if (o.remove) {
			warnq(&o, "Could not read %s.", dir_path);
			goto done;
		}
		if (o.test) {
			msg_error("No such file or directory for %s", dir_path);
			rc = 1;
			goto done;
		}
		dir_set_default(&d);
	} else {
		dir_set_default(&d);
	}

	/* Read the Info file. */
	if (o.debug)
		printf("debug: reading input file %s\n", info_path);
	if (read_info_search(info_path, &infotext) != 0) {
		msg_error("%s for %s", strerror(errno), info_path);
		rc = 1;
		goto done;
	}
	if (!has_node_separator(&infotext)) {
		msg_error("%s: empty file", info_path);
		rc = 1;
		goto done;
	}

	if (o.remove) {
		char *key = dir_info_key(info_path);
		size_t n = dir_remove_file(&d, key, path_base(info_path),
		    o.remove_exactly, o.keep_old);

		free(key);
		if (n == 0) {
			warnq(&o, "no entries found for `%s'; nothing deleted",
			    info_path);
			goto done;
		}
	} else {
		struct info_data id;
		size_t i;
		strlist extra, none;
		int any = 0;

		parse_info(&id, infotext.s, infotext.len);
		sl_init(&extra);
		sl_init(&none);
		if (o.entries.n > 0) {
			install_entries(&d, &o, &none, &o.entries);
			any = 1;
		} else if (o.name != NULL) {
			sbuf e;
			char *key = dir_info_key(info_path);

			sb_init(&e);
			sb_printf(&e, "* %s: (%s).", o.name, key);
			if (o.description != NULL)
				sb_printf(&e, "  %s", o.description);
			sl_push(&extra, e.s);
			sb_free(&e);
			free(key);
			install_entries(&d, &o, &none, &extra);
			any = 1;
		} else {
			for (i = 0; i < id.n; i++) {
				if (id.blocks[i].entries.n == 0)
					continue;
				install_entries(&d, &o, &id.blocks[i].sections,
				    &id.blocks[i].entries);
				any = 1;
			}
			for (i = 0; i < id.dangling.n; i++)
				if (dir_find_section(&d, id.dangling.v[i]) ==
				    NULL)
					dir_add_section(&d, id.dangling.v[i]);
		}
		if (!any)
			warnq(&o, "no info dir entry in `%s'", info_path);
		sl_free(&extra);
		sl_free(&none);
		info_data_free(&id);
	}

	dir_serialize(&d, &outtext);
	if (o.test) {
		printf("test mode, not updating dir file %s\n", dir_path);
		goto done;
	}
	if (o.debug)
		printf("debug: writing dir file %s\n", dir_path);
	(void)dir_existed;
	if (write_dir(dir_path, &outtext) != 0) {
		msg_error("%s: could not write: %s", dir_path,
		    strerror(errno));
		rc = 1;
	}

done:
	if (fflush(stdout) != 0 && rc == 0)
		rc = 1;
	sb_free(&outtext);
	sb_free(&infotext);
	sb_free(&dirtext);
	dir_free(&d);
	sl_free(&o.entries);
	sl_free(&o.sections);
	sl_free(&o.fallback_sections);
	sl_free(&o.positional);
	free(o.info_dir_path);
	return rc;
}
