#ifndef FACIL_BLOG_MARKDOWN_EXT_H
#define FACIL_BLOG_MARKDOWN_EXT_H

#include <stddef.h>

/* Pre-process Markdown extensions outside fenced code blocks:
 * - GFM-style footnotes ([^id] and [^id]: definition)
 * - Static C pre-rendering for <chiri-callout> (0 JS)
 * - Static C structure pre-rendering for <chiri-tabs>/<chiri-tab>
 * Returns a facil.io binary string (free with fio_bstr_free). */
char *markdown_ext_preprocess(const char *md, size_t md_len);

#endif /* FACIL_BLOG_MARKDOWN_EXT_H */
