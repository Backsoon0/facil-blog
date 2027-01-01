#include "render_internal.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

char *render_bstr_append_site_url(char *out, const char *site_url) {
  if (!site_url)
    return out;
  size_t len = strlen(site_url);
  while (len > 0 && site_url[len - 1] == '/')
    len--;
  return blog_bstr_append_html_escaped(out, site_url, len);
}

char *render_bstr_append_site_url_raw(char *out, const char *site_url) {
  if (!site_url)
    return out;
  size_t len = strlen(site_url);
  while (len > 0 && site_url[len - 1] == '/')
    len--;
  return fio_bstr_write(out, site_url, len);
}

/* JSON-LD inside <script>: additionally escapes <, >, & to prevent </script> breakout. */
char *render_bstr_append_json_ld_escaped(char *out, const char *s) {
  if (!s)
    return out;
  for (const unsigned char *p = (const unsigned char *)s; *p; ++p) {
    switch (*p) {
    case '"': out = BSTR_LIT(out, "\\\""); break;
    case '\\': out = BSTR_LIT(out, "\\\\"); break;
    case '\b': out = BSTR_LIT(out, "\\b"); break;
    case '\f': out = BSTR_LIT(out, "\\f"); break;
    case '\n': out = BSTR_LIT(out, "\\n"); break;
    case '\r': out = BSTR_LIT(out, "\\r"); break;
    case '\t': out = BSTR_LIT(out, "\\t"); break;
    case '<': out = BSTR_LIT(out, "\\u003c"); break;
    case '>': out = BSTR_LIT(out, "\\u003e"); break;
    case '&': out = BSTR_LIT(out, "\\u0026"); break;
    default:
      if (*p < 0x20)
        out = fio_bstr_printf(out, "\\u%04x", (unsigned)*p);
      else
        out = fio_bstr_write(out, (const char *)p, 1);
      break;
    }
  }
  return out;
}

static char *bstr_append_site_url_json_ld(char *out, const char *site_url) {
  if (!site_url)
    return out;
  size_t len = strlen(site_url);
  while (len > 0 && site_url[len - 1] == '/')
    len--;
  char tmp[256];
  if (len >= sizeof(tmp))
    len = sizeof(tmp) - 1;
  memcpy(tmp, site_url, len);
  tmp[len] = '\0';
  return render_bstr_append_json_ld_escaped(out, tmp);
}

char *render_bstr_append_abs_url_html(char *out, const char *site_url, const char *url) {
  if (!url || !url[0])
    return out;
  size_t ulen = strlen(url);
  if (blog_is_http_url(url, ulen))
    return blog_bstr_append_html_escaped(out, url, ulen);
  out = render_bstr_append_site_url(out, site_url);
  if (url[0] != '/')
    out = BSTR_LIT(out, "/");
  return blog_bstr_append_html_escaped(out, url, ulen);
}

char *render_bstr_append_abs_url_json_ld(char *out, const char *site_url, const char *url) {
  if (!url || !url[0])
    return out;
  if (blog_is_http_url(url, strlen(url)))
    return render_bstr_append_json_ld_escaped(out, url);
  out = bstr_append_site_url_json_ld(out, site_url);
  if (url[0] != '/')
    out = BSTR_LIT(out, "/");
  return render_bstr_append_json_ld_escaped(out, url);
}

char *render_bstr_append_json_escaped(char *out, const char *s) {
  if (!s)
    return out;
  return fio_bstr_write_escape(out, s, strlen(s));
}

static const char *MONTH_NAMES[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

char *render_bstr_append_formatted_date(char *out,
                                        const blog_config_s *cfg,
                                        int y,
                                        int m,
                                        int d) {
  const char *sep = cfg->date_separator[0] ? cfg->date_separator : ".";
  const char *mon = (m >= 1 && m <= 12) ? MONTH_NAMES[m - 1] : "Jan";

  if (strcmp(cfg->date_format, "MM-DD-YYYY") == 0)
    return fio_bstr_printf(out, "%02d%s%02d%s%04d", m, sep, d, sep, y);
  if (strcmp(cfg->date_format, "DD-MM-YYYY") == 0)
    return fio_bstr_printf(out, "%02d%s%02d%s%04d", d, sep, m, sep, y);
  if (strcmp(cfg->date_format, "MONTH DAY YYYY") == 0)
    return fio_bstr_printf(out, "<span class=\"month\">%s</span> %02d %04d", mon, d, y);
  if (strcmp(cfg->date_format, "DAY MONTH YYYY") == 0)
    return fio_bstr_printf(out, "%02d <span class=\"month\">%s</span> %04d", d, mon, y);
  return fio_bstr_printf(out, "%04d%s%02d%s%02d", y, sep, m, sep, d);
}

/* Format date as RFC 7231 / valid RSS pubDate using facil.io time helpers. */
char *render_bstr_append_rfc822_date(char *out, int y, int m, int d) {
  struct tm tm = {0};
  tm.tm_year = (y >= 1900 ? y : 1970) - 1900;
  tm.tm_mon = (m >= 1 && m <= 12 ? m : 1) - 1;
  tm.tm_mday = (d >= 1 && d <= 31 ? d : 1);
  time_t ts = fio_gm2time(tm);
  char buf[40];
  size_t n = fio_time2rfc7231(buf, ts);
  return fio_bstr_write(out, buf, n);
}

int render_current_year(void) {
  time_t t = time(NULL);
  struct tm lt;
#ifdef _WIN32
  if (localtime_s(&lt, &t) == 0)
    return lt.tm_year + 1900;
#else
  if (localtime_r(&t, &lt) != NULL)
    return lt.tm_year + 1900;
#endif
  return 2026;
}

const char *render_cfg_title(const blog_config_s *cfg, blog_lang_e lang) {
  if (lang == BLOG_LANG_EN && cfg->site_title_en[0])
    return cfg->site_title_en;
  return cfg->site_title;
}

const char *render_cfg_desc(const blog_config_s *cfg, blog_lang_e lang) {
  if (lang == BLOG_LANG_EN && cfg->site_description_en[0])
    return cfg->site_description_en;
  return cfg->site_description;
}

const char *render_lang_prefix(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en" : "";
}

const char *render_lang_home_path(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en/" : "/";
}

const char *render_lang_rss_path(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en/rss.xml" : "/rss.xml";
}

const char *render_lang_atom_path(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en/atom.xml" : "/atom.xml";
}

/* O(1) visibility check using precomputed per-slug lang_mask. */
int render_post_visible_for_lang(const blog_post_s *p, blog_lang_e lang) {
  if (p->lang == lang)
    return 1;
  uint8_t bit = (uint8_t)(1u << ((lang == BLOG_LANG_EN) ? 1 : 0));
  return (p->lang_mask & bit) == 0;
}
