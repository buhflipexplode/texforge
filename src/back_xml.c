/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include "backend.h"

/* DocBook 4.5 stub. */
int
emit_docbook(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args)
{
	sbuf b, t;
	int rc;

	sb_init(&b);
	sb_init(&t);
	xml_escape(&t, texi_doc_title(doc, args->out_name));
	sb_puts(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	    "<!DOCTYPE book PUBLIC \"-//OASIS//DTD DocBook XML V4.5//EN\" "
	    "\"http://www.oasis-open.org/docbook/xml/4.5/docbookx.dtd\">\n"
	    "<book lang=\"en\">\n");
	sb_printf(&b, "<title>%s</title>\n", t.s);
	sb_printf(&b, "<bookinfo><title>%s</title></bookinfo>\n", t.s);
	sb_printf(&b, "<chapter><title>%s</title>\n<para>%s</para>\n"
	    "</chapter>\n</book>\n", t.s, stub_note());
	rc = fwrite(b.s, 1, b.len, fp) == b.len ? 0 : -1;
	sb_free(&t);
	sb_free(&b);
	return rc;
}

/* Texinfo XML stub: well-formed, no DTD reference. */
int
emit_xml(FILE *fp, const struct texi_doc *doc, const struct emit_args *args)
{
	sbuf b, t, n;
	int rc;

	sb_init(&b);
	sb_init(&t);
	sb_init(&n);
	xml_escape(&t, texi_doc_title(doc, args->out_name));
	xml_escape(&n, args->out_name);
	sb_puts(&b, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
	    "<texinfo xml:lang=\"en\">\n");
	sb_printf(&b, "<filename file=\"%s\"/>\n", n.s);
	sb_printf(&b, "<settitle>%s</settitle>\n", t.s);
	sb_puts(&b, "<node name=\"Top\"><nodename>Top</nodename></node>\n");
	sb_printf(&b, "<top><sectiontitle>%s</sectiontitle>\n<para>%s</para>\n"
	    "</top>\n</texinfo>\n", t.s, stub_note());
	rc = fwrite(b.s, 1, b.len, fp) == b.len ? 0 : -1;
	sb_free(&n);
	sb_free(&t);
	sb_free(&b);
	return rc;
}
