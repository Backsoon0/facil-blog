#include "render_internal.h"

#include <stdio.h>

char *render_rss_feed(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const char *prefix = render_lang_prefix(lang);
  char *out = NULL;
  out = BSTR_LIT(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<rss version=\"2.0\">\n<channel>\n<title>");
  out = blog_bstr_append_html_esc_cstr(out, render_cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</title>\n<link>");
  out = render_bstr_append_site_url(out, cfg->site_url);
  out = BSTR_CSTR(out, render_lang_home_path(lang));
  out = BSTR_LIT(out, "</link>\n<description>");
  out = blog_bstr_append_html_esc_cstr(out, render_cfg_desc(cfg, lang));
  out = BSTR_LIT(out, "</description>\n");

  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!render_post_visible_for_lang(p, lang))
      continue;
    out = BSTR_LIT(out, "<item>\n<title>");
    out = blog_bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</title>\n<link>");
    out = render_bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = blog_bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</link>\n<guid>");
    out = render_bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = blog_bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</guid>\n<description>");
    out = blog_bstr_append_html_esc_cstr(out, p->description[0] ? p->description : p->title);
    out = BSTR_LIT(out, "</description>\n<pubDate>");
    out = render_bstr_append_rfc822_date(out, p->year, p->month, p->day);
    out = BSTR_LIT(out, "</pubDate>\n</item>\n");
  }
  out = BSTR_LIT(out, "</channel>\n</rss>\n");
  return out;
}

char *render_atom_feed(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const char *prefix = render_lang_prefix(lang);
  char *out = NULL;
  out = BSTR_LIT(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<feed xmlns=\"http://www.w3.org/2005/Atom\">\n<title>");
  out = blog_bstr_append_html_esc_cstr(out, render_cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</title>\n<id>");
  out = render_bstr_append_site_url(out, cfg->site_url);
  out = BSTR_CSTR(out, render_lang_home_path(lang));
  out = BSTR_LIT(out, "</id>\n<link href=\"");
  out = render_bstr_append_site_url(out, cfg->site_url);
  out = BSTR_CSTR(out, render_lang_home_path(lang));
  out = BSTR_LIT(out, "\"/>\n");

  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!render_post_visible_for_lang(p, lang))
      continue;
    out = BSTR_LIT(out, "<entry>\n<title>");
    out = blog_bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</title>\n<id>");
    out = render_bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = blog_bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</id>\n<link href=\"");
    out = render_bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = blog_bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/\"/>\n<updated>");
    out = blog_bstr_append_html_esc_cstr(
        out, (p->updated_date_raw && p->updated_date_raw[0]) ? p->updated_date_raw : p->pub_date_raw);
    out = BSTR_LIT(out, "T00:00:00Z</updated>\n<summary>");
    out = blog_bstr_append_html_esc_cstr(out, p->description[0] ? p->description : p->title);
    out = BSTR_LIT(out, "</summary>\n</entry>\n");
  }
  out = BSTR_LIT(out, "</feed>\n");
  return out;
}

char *render_posts_json(const blog_snapshot_s *snap, blog_lang_e lang) {
  const char *prefix = render_lang_prefix(lang);
  char *out = BSTR_LIT(NULL, "[");
  size_t emitted = 0;
  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!render_post_visible_for_lang(p, lang))
      continue;
    if (emitted > 0)
      out = BSTR_LIT(out, ",");
    emitted++;
    out = BSTR_LIT(out, "{\"slug\":\"");
    out = render_bstr_append_json_escaped(out, p->slug);
    out = BSTR_LIT(out, "\",\"url\":\"");
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = render_bstr_append_json_escaped(out, p->slug);
    out = BSTR_LIT(out, "/\",\"lang\":\"");
    out = BSTR_CSTR(out, i18n_get(p->lang)->code);
    out = BSTR_LIT(out, "\",\"title\":\"");
    out = render_bstr_append_json_escaped(out, p->title);
    out = BSTR_LIT(out, "\",\"pubDate\":\"");
    out = render_bstr_append_json_escaped(out, p->pub_date_raw);
    out = BSTR_LIT(out, "\",\"description\":\"");
    out = render_bstr_append_json_escaped(out, p->description);
    out = BSTR_LIT(out, "\",\"readingMinutes\":");
    out = fio_bstr_write_i(out, p->reading_minutes);
    out = BSTR_LIT(out, "}");
  }
  out = BSTR_LIT(out, "]");
  return out;
}

char *render_robots_txt(const blog_snapshot_s *snap) {
  char *out = BSTR_LIT(NULL, "User-agent: *\nAllow: /\n\nSitemap: ");
  out = render_bstr_append_site_url_raw(out, snap->config.site_url);
  out = BSTR_LIT(out, "/sitemap.xml\n");
  return out;
}

static char *append_sitemap_url(char *out,
                                const char *site_url,
                                const char *loc_path,
                                const char *zh_path,
                                const char *en_path,
                                const char *lastmod) {
  out = BSTR_LIT(out, "<url>\n<loc>");
  out = render_bstr_append_site_url(out, site_url);
  out = blog_bstr_append_html_esc_cstr(out, loc_path);
  out = BSTR_LIT(out, "</loc>\n");
  if (lastmod && lastmod[0]) {
    out = BSTR_LIT(out, "<lastmod>");
    out = blog_bstr_append_html_esc_cstr(out, lastmod);
    out = BSTR_LIT(out, "</lastmod>\n");
  }
  if (zh_path && en_path) {
    out = BSTR_LIT(out, "<xhtml:link rel=\"alternate\" hreflang=\"zh-CN\" href=\"");
    out = render_bstr_append_site_url(out, site_url);
    out = blog_bstr_append_html_esc_cstr(out, zh_path);
    out = BSTR_LIT(out, "\"/>\n<xhtml:link rel=\"alternate\" hreflang=\"en\" href=\"");
    out = render_bstr_append_site_url(out, site_url);
    out = blog_bstr_append_html_esc_cstr(out, en_path);
    out = BSTR_LIT(out, "\"/>\n<xhtml:link rel=\"alternate\" hreflang=\"x-default\" href=\"");
    out = render_bstr_append_site_url(out, site_url);
    out = blog_bstr_append_html_esc_cstr(out, zh_path);
    out = BSTR_LIT(out, "\"/>\n");
  }
  out = BSTR_LIT(out, "</url>\n");
  return out;
}

char *render_sitemap_xml(const blog_snapshot_s *snap) {
  const blog_config_s *cfg = &snap->config;
  const char *latest_date = NULL;
  if (snap->post_count > 0) {
    const blog_post_s *top = &snap->posts[0];
    latest_date = (top->updated_date_raw && top->updated_date_raw[0])
                      ? top->updated_date_raw
                      : top->pub_date_raw;
  }
  char *out = BSTR_LIT(
      NULL,
      "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
      "<urlset xmlns=\"http://www.sitemaps.org/schemas/sitemap/0.9\" "
      "xmlns:xhtml=\"http://www.w3.org/1999/xhtml\">\n");

  out = append_sitemap_url(out, cfg->site_url, "/", "/", "/en/", latest_date);
  out = append_sitemap_url(out, cfg->site_url, "/en/", "/", "/en/", latest_date);
  if (cfg->bangumi_enabled) {
    out = append_sitemap_url(out, cfg->site_url, "/bangumi/", "/bangumi/", "/en/bangumi/", latest_date);
    out = append_sitemap_url(out, cfg->site_url, "/en/bangumi/", "/bangumi/", "/en/bangumi/", latest_date);
  }

  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    char zh_path[256];
    char en_path[256];
    snprintf(zh_path, sizeof(zh_path), "/%s/", p->slug);
    snprintf(en_path, sizeof(en_path), "/en/%s/", p->slug);
    const char *loc = (p->lang == BLOG_LANG_EN) ? en_path : zh_path;
    const char *lastmod = (p->updated_date_raw && p->updated_date_raw[0])
                              ? p->updated_date_raw
                              : p->pub_date_raw;
    int bilingual = (p->lang_mask == 3u);
    out = append_sitemap_url(out,
                             cfg->site_url,
                             loc,
                             bilingual ? zh_path : NULL,
                             bilingual ? en_path : NULL,
                             lastmod);
  }

  out = BSTR_LIT(out, "</urlset>\n");
  return out;
}
