#ifndef FACIL_BLOG_EMBED_H
#define FACIL_BLOG_EMBED_H

#include "fio_runtime.h"

#include <stddef.h>

/* Preprocess Chiri ::directive{...} lines outside fenced code blocks into raw HTML.
 * `link_meta` is an optional FIOBJ hash loaded from content/link-cards.json
 * (may be FIOBJ_INVALID).
 * Returns a newly allocated facil.io binary string (free with fio_bstr_free). */
char *embed_preprocess_markdown(const char *md,
                                size_t md_len,
                                FIOBJ link_meta,
                                int enable_link_card);

#endif /* FACIL_BLOG_EMBED_H */
