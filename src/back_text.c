/* SPDX-License-Identifier: 0BSD */
#include "posix.h"

#include <string.h>

#include "backend.h"

/* Plain text stub; also used for Info output without node headers. */
int
emit_plaintext(FILE *fp, const struct texi_doc *doc,
    const struct emit_args *args)
{
	const char *title = texi_doc_title(doc, args->out_name);
	size_t i, n = strlen(title);

	fprintf(fp, "%s\n", title);
	for (i = 0; i < n; i++)
		fputc('*', fp);
	fprintf(fp, "\n\n%s\n", stub_note());
	return ferror(fp) ? -1 : 0;
}
