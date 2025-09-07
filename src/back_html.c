/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include "backend.h"

/* HTML stub: a complete, well-formed HTML5 page. */
int
emit_html(FILE *fp, const struct texi_doc *doc, const struct emit_args *args)
{
	sbuf b, t;
	int rc;

	sb_init(&b);
	sb_init(&t);
	xml_escape(&t, texi_doc_title(doc, args->out_name));
	sb_puts(&b, "<!DOCTYPE html>\n<html lang=\"en\">\n<head>\n"
	    "<meta charset=\"utf-8\">\n");
	sb_printf(&b, "<title>%s</title>\n", t.s);
	sb_puts(&b, "<meta name=\"generator\" content=\"texforge\">\n"
	    "</head>\n<body>\n");
	sb_printf(&b, "<h1 class=\"top\">%s</h1>\n", t.s);
	sb_printf(&b, "<p>%s</p>\n", stub_note());
	sb_puts(&b, "</body>\n</html>\n");
	rc = fwrite(b.s, 1, b.len, fp) == b.len ? 0 : -1;
	sb_free(&t);
	sb_free(&b);
	return rc;
}
