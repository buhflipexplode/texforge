/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <errno.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "util.h"

static const char *prog_name = "texforge";

void
msg_set_prog(const char *name)
{
	prog_name = name;
}

const char *
msg_prog(void)
{
	return prog_name;
}

static void
vmsg(const char *kind, const char *fmt, va_list ap)
{
	fflush(stdout);
	fprintf(stderr, "%s: ", prog_name);
	if (kind != NULL)
		fprintf(stderr, "%s: ", kind);
	vfprintf(stderr, fmt, ap);
	fputc('\n', stderr);
}

void
msg_error(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vmsg(NULL, fmt, ap);
	va_end(ap);
}

void
msg_warn(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vmsg("warning", fmt, ap);
	va_end(ap);
}

void
msg_fatal(const char *fmt, ...)
{
	va_list ap;

	va_start(ap, fmt);
	vmsg(NULL, fmt, ap);
	va_end(ap);
	exit(1);
}

void *
xmalloc(size_t n)
{
	void *p = malloc(n != 0 ? n : 1);

	if (p == NULL)
		msg_fatal("out of memory");
	return p;
}

void *
xrealloc(void *p, size_t n)
{
	p = realloc(p, n != 0 ? n : 1);
	if (p == NULL)
		msg_fatal("out of memory");
	return p;
}

char *
xstrndup(const char *s, size_t n)
{
	char *r = xmalloc(n + 1);

	memcpy(r, s, n);
	r[n] = '\0';
	return r;
}

char *
xstrdup(const char *s)
{
	return xstrndup(s, strlen(s));
}

void
sb_init(sbuf *b)
{
	b->cap = 64;
	b->len = 0;
	b->s = xmalloc(b->cap);
	b->s[0] = '\0';
}

void
sb_free(sbuf *b)
{
	free(b->s);
	b->s = NULL;
	b->len = b->cap = 0;
}

void
sb_reset(sbuf *b)
{
	b->len = 0;
	b->s[0] = '\0';
}

static void
sb_grow(sbuf *b, size_t extra)
{
	size_t need = b->len + extra + 1;

	if (need <= b->cap)
		return;
	while (b->cap < need)
		b->cap *= 2;
	b->s = xrealloc(b->s, b->cap);
}

void
sb_putc(sbuf *b, int c)
{
	sb_grow(b, 1);
	b->s[b->len++] = (char)c;
	b->s[b->len] = '\0';
}

void
sb_putn(sbuf *b, const char *s, size_t n)
{
	sb_grow(b, n);
	memcpy(b->s + b->len, s, n);
	b->len += n;
	b->s[b->len] = '\0';
}

void
sb_puts(sbuf *b, const char *s)
{
	sb_putn(b, s, strlen(s));
}

void
sb_printf(sbuf *b, const char *fmt, ...)
{
	va_list ap;
	va_list ap2;
	int n;

	va_start(ap, fmt);
	va_copy(ap2, ap);
	n = vsnprintf(NULL, 0, fmt, ap);
	va_end(ap);
	if (n > 0) {
		sb_grow(b, (size_t)n);
		vsnprintf(b->s + b->len, (size_t)n + 1, fmt, ap2);
		b->len += (size_t)n;
	}
	va_end(ap2);
}

void
sl_init(strlist *l)
{
	l->v = NULL;
	l->n = 0;
	l->cap = 0;
}

void
sl_free(strlist *l)
{
	size_t i;

	for (i = 0; i < l->n; i++)
		free(l->v[i]);
	free(l->v);
	sl_init(l);
}

void
sl_push(strlist *l, const char *s)
{
	if (l->n == l->cap) {
		l->cap = l->cap != 0 ? l->cap * 2 : 8;
		l->v = xrealloc(l->v, l->cap * sizeof(*l->v));
	}
	l->v[l->n++] = xstrdup(s);
}

void
sl_truncate(strlist *l, size_t n)
{
	while (l->n > n)
		free(l->v[--l->n]);
}

const char *
path_base(const char *p)
{
	const char *s = strrchr(p, '/');

	return s != NULL ? s + 1 : p;
}

char *
path_dir(const char *p)
{
	const char *s = strrchr(p, '/');

	if (s == NULL)
		return xstrdup(".");
	if (s == p)
		return xstrdup("/");
	return xstrndup(p, (size_t)(s - p));
}

char *
path_strip_ext(const char *p)
{
	const char *b = path_base(p);
	const char *dot = strrchr(b, '.');

	if (dot == NULL || dot == b)
		return xstrdup(p);
	return xstrndup(p, (size_t)(dot - p));
}

int
path_is_dir(const char *p)
{
	struct stat st;

	return stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

int
path_exists(const char *p)
{
	struct stat st;

	return stat(p, &st) == 0;
}

int
path_mkdirs(const char *dir)
{
	char *tmp;
	size_t i, n;
	int rc = 0;

	if (dir[0] == '\0' || path_is_dir(dir))
		return 0;
	tmp = xstrdup(dir);
	n = strlen(tmp);
	while (n > 1 && tmp[n - 1] == '/')
		tmp[--n] = '\0';
	for (i = 1; i <= n; i++) {
		if (tmp[i] != '/' && tmp[i] != '\0')
			continue;
		tmp[i] = '\0';
		if (mkdir(tmp, 0777) != 0 && errno != EEXIST) {
			rc = -1;
			break;
		}
		if (i < n)
			tmp[i] = '/';
	}
	if (rc == 0 && !path_is_dir(tmp)) {
		errno = ENOTDIR;
		rc = -1;
	}
	free(tmp);
	return rc;
}

int
path_mkparents(const char *file)
{
	char *d;
	int rc;

	if (strchr(file, '/') == NULL)
		return 0;
	d = path_dir(file);
	rc = path_mkdirs(d);
	free(d);
	return rc;
}

int
read_stream(FILE *fp, sbuf *out)
{
	char buf[8192];
	size_t n;

	while ((n = fread(buf, 1, sizeof buf, fp)) > 0)
		sb_putn(out, buf, n);
	return ferror(fp) ? -1 : 0;
}

int
read_file(const char *path, sbuf *out)
{
	FILE *fp = fopen(path, "rb");
	int rc, saved;

	if (fp == NULL)
		return -1;
	rc = read_stream(fp, out);
	saved = errno;
	fclose(fp);
	errno = saved;
	return rc;
}

int
ascii_lower(int c)
{
	return (c >= 'A' && c <= 'Z') ? c - 'A' + 'a' : c;
}

int
ascii_isspace(int c)
{
	return c == ' ' || c == '\t' || c == '\n' || c == '\r' ||
	    c == '\f' || c == '\v';
}

int
ascii_casecmp(const char *a, const char *b)
{
	for (;; a++, b++) {
		int ca = ascii_lower((unsigned char)*a);
		int cb = ascii_lower((unsigned char)*b);

		if (ca != cb)
			return ca - cb;
		if (ca == 0)
			return 0;
	}
}
