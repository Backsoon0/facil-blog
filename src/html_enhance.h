#ifndef FACIL_BLOG_HTML_ENHANCE_H
#define FACIL_BLOG_HTML_ENHANCE_H

#include <stddef.h>

/* Per-post detected feature flags for on-demand frontend script injection. */
#define BLOG_FEAT_MATH       (1u << 0)
#define BLOG_FEAT_IMAGES     (1u << 1)
#define BLOG_FEAT_EMBEDS     (1u << 2)
#define BLOG_FEAT_FOOTNOTES  (1u << 3)
#define BLOG_FEAT_WIDGETS    (1u << 4)
#define BLOG_FEAT_EXTRAS_CSS (1u << 5)

/* Build-time HTML post-processing:
 * - Monochrome syntax highlighting inside <pre><code class="language-...">
 * - Pre-wrapped .copy-code-wrapper + copy button on code blocks
 * - Standalone <p><img alt="..."></p> -> <figure><img loading="lazy" data-preview="true"><figcaption>
 * - Adds loading="lazy" (and data-preview="true" outside links/cards) on prose images.
 * Caller frees the returned malloc'd string. */
char *blog_enhance_post_html(const char *html, size_t len);

/* Inspect enhanced post HTML to detect which optional frontend modules are needed. */
unsigned int blog_detect_post_features(const char *html, int enable_katex);

#endif /* FACIL_BLOG_HTML_ENHANCE_H */
