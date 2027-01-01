#ifndef FACIL_BLOG_RENDER_H
#define FACIL_BLOG_RENDER_H

#include "blog.h"
#include "i18n.h"

/* All render functions return a facil.io binary string (free with fio_bstr_free).
 * Called during snapshot construction in blog_store_reload(). */
char *render_home_page(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_bangumi_page(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_music_partial(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_post_page(const blog_snapshot_s *snap,
                       const blog_post_s *post,
                       blog_lang_e lang);
char *render_404_page(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_rss_feed(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_atom_feed(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_posts_json(const blog_snapshot_s *snap, blog_lang_e lang);
char *render_robots_txt(const blog_snapshot_s *snap);
char *render_sitemap_xml(const blog_snapshot_s *snap);

#endif /* FACIL_BLOG_RENDER_H */
