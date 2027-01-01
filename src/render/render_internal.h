#ifndef FACIL_BLOG_RENDER_INTERNAL_H
#define FACIL_BLOG_RENDER_INTERNAL_H

#include "render.h"
#include "util.h"

#include <stddef.h>
#include <string.h>

typedef struct render_head_opts_s {
  const char *page_title;
  const char *headline;
  const char *page_desc;
  const char *canonical_path;
  const char *zh_path;
  const char *en_path;
  const char *og_type;
  const char *pub_date_raw;
  const char *updated_date_raw;
  const char *image_url;
  int is_post;
  int load_post_extras;
  int load_katex;
  int load_bangumi;
} render_head_opts_s;

/* render_fmt.c */
char *render_bstr_append_site_url(char *out, const char *site_url);
char *render_bstr_append_site_url_raw(char *out, const char *site_url);
char *render_bstr_append_json_ld_escaped(char *out, const char *s);
char *render_bstr_append_abs_url_html(char *out, const char *site_url, const char *url);
char *render_bstr_append_abs_url_json_ld(char *out, const char *site_url, const char *url);
char *render_bstr_append_json_escaped(char *out, const char *s);
char *render_bstr_append_formatted_date(char *out,
                                        const blog_config_s *cfg,
                                        int y,
                                        int m,
                                        int d);
char *render_bstr_append_rfc822_date(char *out, int y, int m, int d);
int render_current_year(void);
const char *render_cfg_title(const blog_config_s *cfg, blog_lang_e lang);
const char *render_cfg_desc(const blog_config_s *cfg, blog_lang_e lang);
const char *render_lang_prefix(blog_lang_e lang);
const char *render_lang_home_path(blog_lang_e lang);
const char *render_lang_rss_path(blog_lang_e lang);
const char *render_lang_atom_path(blog_lang_e lang);
int render_post_visible_for_lang(const blog_post_s *p, blog_lang_e lang);

/* render_layout.c */
char *render_bstr_append_waline_config_attr(char *out,
                                            const blog_config_s *cfg,
                                            blog_lang_e lang);
char *render_append_back_button(char *out, blog_lang_e lang, const i18n_strings_s *tr);
char *render_append_html_head(char *out,
                              const blog_snapshot_s *snap,
                              blog_lang_e lang,
                              const render_head_opts_s *opts);
char *render_append_header(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *other_path,
                           int is_home);
char *render_append_footer(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *other_path);
char *render_append_html_tail(char *out,
                              const blog_snapshot_s *snap,
                              blog_lang_e lang,
                              int is_post,
                              unsigned int post_features,
                              int load_bangumi);

#endif /* FACIL_BLOG_RENDER_INTERNAL_H */
