/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <string.h>

#include "backend.h"
#include "version.h"

/*
 * Info stub: preamble with the directory entries, one "Top" node, a tag
 * table and the coding trailer.  The tag table offset of a node is the
 * byte position of the 0x1f that precedes its header.
 */
int
emit_info(FILE *fp, const struct texi_doc *doc, const struct emit_args *args)
{
	sbuf b;
	size_t i, j, node_off, k, tl;
	const char *title;
	int rc;

	sb_init(&b);
	sb_printf(&b, "This is %s, produced by texforge %s from %s.\n\n",
	    args->out_name, TEXFORGE_VERSION, args->input);
	for (i = 0; i < doc->nblocks; i++) {
		const struct texi_dirblock *blk = &doc->blocks[i];

		for (j = 0; j < blk->categories.n; j++)
			sb_printf(&b, "INFO-DIR-SECTION %s\n",
			    blk->categories.v[j]);
		sb_puts(&b, "START-INFO-DIR-ENTRY\n");
		sb_putn(&b, blk->text.s, blk->text.len);
		sb_puts(&b, "END-INFO-DIR-ENTRY\n\n");
	}
	if (doc->nblocks == 0)
		sb_putc(&b, '\n');
	node_off = b.len;
	sb_puts(&b, "\037\n");
	sb_printf(&b, "File: %s,  Node: Top,  Up: (dir)\n\n", args->out_name);
	title = texi_doc_title(doc, "Untitled");
	sb_printf(&b, "%s\n", title);
	tl = strlen(title);
	for (k = 0; k < tl; k++)
		sb_putc(&b, '*');
	sb_puts(&b, "\n\n");
	sb_printf(&b, "%s\n\n", stub_note());
	sb_puts(&b, "\037\nTag Table:\n");
	sb_printf(&b, "Node: Top\177%lu\n", (unsigned long)node_off);
	sb_puts(&b, "\037\nEnd Tag Table\n\n");
	sb_puts(&b, "\037\nLocal Variables:\ncoding: utf-8\nEnd:\n");
	rc = fwrite(b.s, 1, b.len, fp) == b.len ? 0 : -1;
	sb_free(&b);
	return rc;
}
