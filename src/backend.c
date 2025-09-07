/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include "backend.h"

static const struct backend backends[] = {
	{ "info", TEXI_INFO, emit_info },
	{ "html", TEXI_HTML, emit_html },
	{ "plaintext", TEXI_PLAINTEXT, emit_plaintext },
	{ "docbook", TEXI_DOCBOOK, emit_docbook },
	{ "xml", TEXI_XML, emit_xml },
};

const struct backend *
backend_for(enum texi_format fmt)
{
	size_t i;

	for (i = 0; i < sizeof backends / sizeof backends[0]; i++)
		if (backends[i].fmt == fmt)
			return &backends[i];
	return &backends[0];
}

const char *
stub_note(void)
{
	return "This document was not converted. It was produced by texforge, "
	    "a stand-in for the Texinfo converter that records the title and "
	    "the output name but does not translate the Texinfo source. "
	    "Read the Texinfo source file for the manual text.";
}

void
xml_escape(sbuf *out, const char *s)
{
	for (; *s != '\0'; s++) {
		switch (*s) {
		case '&':
			sb_puts(out, "&amp;");
			break;
		case '<':
			sb_puts(out, "&lt;");
			break;
		case '>':
			sb_puts(out, "&gt;");
			break;
		case '"':
			sb_puts(out, "&quot;");
			break;
		default:
			sb_putc(out, *s);
		}
	}
}
