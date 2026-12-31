#ifndef FACIL_BLOG_RENDER_H
#define FACIL_BLOG_RENDER_H

#include "blog.h"
#include "i18n.h"

/* All render functions return a facil.io binary string (free with fio_bstr_free).
 * Caller must hold store->lock during the call. */
char *render_home_page(const blog_store_s *store, blog_lang_e lang);
char *render_post_page(const blog_store_s *store,
                       const blog_post_s *post,
                       blog_lang_e lang);
char *render_404_page(const blog_store_s *store, blog_lang_e lang);
char *render_rss_feed(const blog_store_s *store, blog_lang_e lang);
char *render_atom_feed(const blog_store_s *store, blog_lang_e lang);
char *render_posts_json(const blog_store_s *store, blog_lang_e lang);

#endif /* FACIL_BLOG_RENDER_H */
