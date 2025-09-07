/* SPDX-License-Identifier: 0BSD */
#ifndef TEXFORGE_UTIL_H
#define TEXFORGE_UTIL_H

#include <stddef.h>
#include <stdio.h>

/* Program name used as the prefix of diagnostics. */
void msg_set_prog(const char *name);
const char *msg_prog(void);
void msg_error(const char *fmt, ...);
void msg_warn(const char *fmt, ...);
void msg_fatal(const char *fmt, ...);

void *xmalloc(size_t n);
void *xrealloc(void *p, size_t n);
char *xstrdup(const char *s);
char *xstrndup(const char *s, size_t n);

/* Growable byte buffer; always NUL-terminated once initialised. */
typedef struct {
	char *s;
	size_t len;
	size_t cap;
} sbuf;

void sb_init(sbuf *b);
void sb_free(sbuf *b);
void sb_reset(sbuf *b);
void sb_putc(sbuf *b, int c);
void sb_putn(sbuf *b, const char *s, size_t n);
void sb_puts(sbuf *b, const char *s);
void sb_printf(sbuf *b, const char *fmt, ...);

/* Growable list of owned strings. */
typedef struct {
	char **v;
	size_t n;
	size_t cap;
} strlist;

void sl_init(strlist *l);
void sl_free(strlist *l);
void sl_push(strlist *l, const char *s);	/* copies s */
void sl_truncate(strlist *l, size_t n);		/* frees entries from n on */

/* Paths. */
const char *path_base(const char *p);		/* pointer into p */
char *path_dir(const char *p);			/* allocated; "." if none */
char *path_strip_ext(const char *p);		/* allocated; drops last ".x" */
int path_is_dir(const char *p);
int path_exists(const char *p);
int path_mkdirs(const char *dir);		/* mkdir -p; 0 or -1 */
int path_mkparents(const char *file);		/* mkdir -p of the parent */

/* Whole-file input; returns 0 or -1 with errno set. */
int read_stream(FILE *fp, sbuf *out);
int read_file(const char *path, sbuf *out);

/* ASCII helpers independent of the locale. */
int ascii_lower(int c);
int ascii_isspace(int c);
int ascii_casecmp(const char *a, const char *b);

#endif
