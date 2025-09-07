/* SPDX-License-Identifier: 0BSD */
#ifndef TEXFORGE_DIRFILE_H
#define TEXFORGE_DIRFILE_H

/*
 * Model of an Info "dir" file: a fixed header ending in the "* Menu:"
 * line, a list of sections (a heading line followed by entries), and an
 * optional tail that starts at a 0x1f line.
 */

#include <stddef.h>

#include "util.h"

struct dir_item {
	char *text;		/* one or more lines, no final newline */
	char *name;		/* entry name, NULL if not an entry */
	int fresh;		/* inserted by the current dir_add_entries call */
};

struct dir_section {
	char *name;
	struct dir_item *items;
	size_t n;
	size_t cap;
};

struct dirfile {
	strlist head;		/* lines up to and including "* Menu:" */
	strlist lead;		/* lines between the menu line and section 1 */
	struct dir_section *sec;
	size_t nsec;
	size_t sec_cap;
	strlist tail;		/* from the first 0x1f line on */
};

struct format_opts {
	int calign;		/* column where descriptions start (1-based) */
	int align;		/* column for wrapped lines (1-based) */
	int maxwidth;
	int no_indent;
};

void dir_init(struct dirfile *d);
void dir_free(struct dirfile *d);
void dir_set_default(struct dirfile *d);
void dir_parse(struct dirfile *d, const char *text, size_t len);
void dir_serialize(const struct dirfile *d, sbuf *out);

/* Section lookup by exact name; NULL if absent. */
struct dir_section *dir_find_section(struct dirfile *d, const char *name);
/* Creates the section, placed before the first greater one (case-blind). */
struct dir_section *dir_add_section(struct dirfile *d, const char *name);

/*
 * Adds ENTRIES (each a multi-line text) to SEC.  An existing entry with
 * the same name is replaced unless KEEP_OLD, in which case the new one is
 * dropped.  IS_NEW is set for a section that has just been created: its
 * entries are stored sorted by name.
 */
void dir_add_entries(struct dir_section *sec, char *const *entries, size_t n,
    int keep_old, int is_new);

/*
 * Removes entries whose target file matches.  KEY is the info file name
 * with directory, compression and ".info" suffixes removed; with EXACT
 * the target must equal BASENAME.  Sections left without entries are
 * removed unless KEEP_OLD.  Returns the number of entries removed.
 */
size_t dir_remove_file(struct dirfile *d, const char *key, const char *basename,
    int exact, int keep_old);

/* Formats one entry (lines joined by newlines) for insertion. */
char *dir_format_entry(const char *raw, const struct format_opts *fo);

/* Name of an entry text ("* Name: ..."); allocated. */
char *dir_entry_name(const char *text);

/* "foo" for "dir/foo.info.gz"; allocated. */
char *dir_info_key(const char *path);

#endif
