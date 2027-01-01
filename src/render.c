#include "render.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define BSTR_LIT(b, lit) fio_bstr_write((b), (lit), sizeof(lit) - 1)
#define BSTR_CSTR(b, s)  fio_bstr_write((b), (s), strlen(s))

/* *****************************************************************************
Escaping, URL & Date Formatting Helpers
***************************************************************************** */

static char *bstr_append_html_escaped(char *out, const char *s, size_t len) {
  if (!s || !len)
    return out;
  size_t start = 0;
  for (size_t i = 0; i < len; ++i) {
    const char *rep = NULL;
    size_t rlen = 0;
    switch (s[i]) {
    case '&':
      rep = "&amp;";
      rlen = 5;
      break;
    case '<':
      rep = "&lt;";
      rlen = 4;
      break;
    case '>':
      rep = "&gt;";
      rlen = 4;
      break;
    case '"':
      rep = "&quot;";
      rlen = 6;
      break;
    case '\'':
      rep = "&#39;";
      rlen = 5;
      break;
    default: break;
    }
    if (rep) {
      if (i > start)
        out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, rep, rlen);
      start = i + 1;
    }
  }
  if (len > start)
    out = fio_bstr_write(out, s + start, len - start);
  return out;
}

static char *bstr_append_html_esc_cstr(char *out, const char *s) {
  if (!s)
    return out;
  return bstr_append_html_escaped(out, s, strlen(s));
}

static char *bstr_append_site_url(char *out, const char *site_url) {
  if (!site_url)
    return out;
  size_t len = strlen(site_url);
  while (len > 0 && site_url[len - 1] == '/')
    len--;
  return bstr_append_html_escaped(out, site_url, len);
}

static char *bstr_append_site_url_raw(char *out, const char *site_url) {
  if (!site_url)
    return out;
  size_t len = strlen(site_url);
  while (len > 0 && site_url[len - 1] == '/')
    len--;
  return fio_bstr_write(out, site_url, len);
}

static char *bstr_append_json_ld_escaped(char *out, const char *s) {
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
      if (*p < 0x20) {
        char u[8];
        snprintf(u, sizeof(u), "\\u%04x", (unsigned)*p);
        out = fio_bstr_write(out, u, 6);
      } else {
        out = fio_bstr_write(out, (const char *)p, 1);
      }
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
  return bstr_append_json_ld_escaped(out, tmp);
}

static int is_absolute_http_url(const char *url) {
  if (!url)
    return 0;
  return (strncmp(url, "https://", 8) == 0 || strncmp(url, "http://", 7) == 0);
}

static char *bstr_append_abs_url_html(char *out, const char *site_url, const char *url) {
  if (!url || !url[0])
    return out;
  if (is_absolute_http_url(url))
    return bstr_append_html_esc_cstr(out, url);
  out = bstr_append_site_url(out, site_url);
  if (url[0] != '/')
    out = BSTR_LIT(out, "/");
  return bstr_append_html_esc_cstr(out, url);
}

static char *bstr_append_abs_url_json_ld(char *out, const char *site_url, const char *url) {
  if (!url || !url[0])
    return out;
  if (is_absolute_http_url(url))
    return bstr_append_json_ld_escaped(out, url);
  out = bstr_append_site_url_json_ld(out, site_url);
  if (url[0] != '/')
    out = BSTR_LIT(out, "/");
  return bstr_append_json_ld_escaped(out, url);
}

static char *bstr_append_json_escaped(char *out, const char *s) {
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
    default:
      if (*p < 0x20) {
        char u[8];
        snprintf(u, sizeof(u), "\\u%04x", (unsigned)*p);
        out = fio_bstr_write(out, u, 6);
      } else {
        out = fio_bstr_write(out, (const char *)p, 1);
      }
      break;
    }
  }
  return out;
}

static const char *MONTH_NAMES[12] = {
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec"};

static const char *WEEKDAY_NAMES[7] = {
    "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};

static char *bstr_append_formatted_date(char *out,
                                        const blog_config_s *cfg,
                                        int y,
                                        int m,
                                        int d) {
  char buf[64];
  const char *sep = cfg->date_separator[0] ? cfg->date_separator : ".";
  const char *mon = (m >= 1 && m <= 12) ? MONTH_NAMES[m - 1] : "Jan";

  if (strcmp(cfg->date_format, "MM-DD-YYYY") == 0) {
    snprintf(buf, sizeof(buf), "%02d%s%02d%s%04d", m, sep, d, sep, y);
    return BSTR_CSTR(out, buf);
  }
  if (strcmp(cfg->date_format, "DD-MM-YYYY") == 0) {
    snprintf(buf, sizeof(buf), "%02d%s%02d%s%04d", d, sep, m, sep, y);
    return BSTR_CSTR(out, buf);
  }
  if (strcmp(cfg->date_format, "MONTH DAY YYYY") == 0) {
    snprintf(buf, sizeof(buf), "<span class=\"month\">%s</span> %02d %04d", mon, d, y);
    return BSTR_CSTR(out, buf);
  }
  if (strcmp(cfg->date_format, "DAY MONTH YYYY") == 0) {
    snprintf(buf, sizeof(buf), "%02d <span class=\"month\">%s</span> %04d", d, mon, y);
    return BSTR_CSTR(out, buf);
  }
  snprintf(buf, sizeof(buf), "%04d%s%02d%s%02d", y, sep, m, sep, d);
  return BSTR_CSTR(out, buf);
}

/* Pure thread-safe Sakamoto weekday calculation (0=Sun .. 6=Sat) */
static int gregorian_weekday(int y, int m, int d) {
  static const int t[12] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
  if (m < 1 || m > 12)
    m = 1;
  if (d < 1 || d > 31)
    d = 1;
  if (m < 3)
    y -= 1;
  int w = (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
  return w < 0 ? (w + 7) : w;
}

static char *bstr_append_rfc822_date(char *out, int y, int m, int d) {
  const char *wday = WEEKDAY_NAMES[gregorian_weekday(y, m, d)];
  const char *mon = (m >= 1 && m <= 12) ? MONTH_NAMES[m - 1] : "Jan";
  char buf[64];
  snprintf(buf, sizeof(buf), "%s, %02d %s %04d 00:00:00 +0000", wday, d, mon, y);
  return BSTR_CSTR(out, buf);
}

static int current_year(void) {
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

static const char *cfg_title(const blog_config_s *cfg, blog_lang_e lang) {
  if (lang == BLOG_LANG_EN && cfg->site_title_en[0])
    return cfg->site_title_en;
  return cfg->site_title;
}

static const char *cfg_desc(const blog_config_s *cfg, blog_lang_e lang) {
  if (lang == BLOG_LANG_EN && cfg->site_description_en[0])
    return cfg->site_description_en;
  return cfg->site_description;
}

static const char *lang_prefix(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en" : "";
}

static const char *lang_home_path(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en/" : "/";
}

static const char *lang_rss_path(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en/rss.xml" : "/rss.xml";
}

static const char *lang_atom_path(blog_lang_e lang) {
  return (lang == BLOG_LANG_EN) ? "/en/atom.xml" : "/atom.xml";
}

/* O(1) visibility check using precomputed per-slug lang_mask. */
static int post_visible_for_lang(const blog_post_s *p, blog_lang_e lang) {
  if (p->lang == lang)
    return 1;
  uint8_t bit = (uint8_t)(1u << ((lang == BLOG_LANG_EN) ? 1 : 0));
  return (p->lang_mask & bit) == 0;
}

/* *****************************************************************************
Shared Layout Fragments
***************************************************************************** */

static const char THEME_MANAGER_HEAD[] =
    "<style>"
    ":root{--bg:#ffffff;}"
    "html.dark{--bg:#1c1c1c;}"
    "html{background-color:var(--bg);color-scheme:light;}"
    "html.dark{color-scheme:dark;}"
    "</style>"
    "<script>"
    "(function(){"
    "var q=window.matchMedia('(prefers-color-scheme: dark)');"
    "var K='chiri-theme';"
    "window.ThemeManager={"
    "getSystem:function(){return q.matches?'dark':'light';},"
    "getStored:function(){try{return localStorage.getItem(K);}catch(e){return null;}},"
    "setStored:function(t){try{if(t==='system')localStorage.removeItem(K);else localStorage.setItem(K,t);}catch(e){}},"
    "getEffective:function(){return this.getStored()||this.getSystem();},"
    "apply:function(t){document.documentElement.classList.remove('light','dark');document.documentElement.classList.add(t);},"
    "toggle:function(){var n=this.getEffective()==='dark'?'light':'dark';this.setStored(n);this.apply(n);}"
    "};"
    "window.ThemeManager.apply(window.ThemeManager.getEffective());"
    "q.addEventListener('change',function(e){var n=e.matches?'dark':'light';window.ThemeManager.setStored(n);window.ThemeManager.apply(n);});"
    "})();"
    "</script>";

static const char GRADIENT_MASK_HTML[] =
    "<div class=\"gradient-mask\" aria-hidden=\"true\">"
    "<div class=\"gradient-mask__blur\"></div>"
    "<div class=\"gradient-mask__background\"></div>"
    "</div>";

static int is_safe_analytics_id(const char *s) {
  if (!s || !s[0])
    return 0;
  for (const char *p = s; *p; ++p) {
    char c = *p;
    if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
          (c >= '0' && c <= '9') || c == '-' || c == '_'))
      return 0;
  }
  return 1;
}

static char *bstr_append_json_str_list(char *out, const char *nl_list) {
  const char *p = nl_list;
  int first = 1;
  while (p && *p) {
    const char *nl = strchr(p, '\n');
    size_t len = nl ? (size_t)(nl - p) : strlen(p);
    if (len > 0) {
      char tmp[256];
      if (len >= sizeof(tmp))
        len = sizeof(tmp) - 1;
      memcpy(tmp, p, len);
      tmp[len] = '\0';
      if (!first)
        out = BSTR_LIT(out, ",");
      first = 0;
      out = BSTR_LIT(out, "\"");
      out = bstr_append_json_escaped(out, tmp);
      out = BSTR_LIT(out, "\"");
    }
    if (!nl)
      break;
    p = nl + 1;
  }
  return out;
}

static char *bstr_append_waline_config_attr(char *out, const blog_config_s *cfg, blog_lang_e lang) {
  char *json = NULL;
  const char *eff_lang = (lang == BLOG_LANG_EN) ? "en"
                                                : (cfg->comment_lang[0] ? cfg->comment_lang : "zh-CN");
  json = BSTR_LIT(json, "{\"serverURL\":\"");
  json = bstr_append_json_escaped(json, cfg->comment_server_url);
  json = BSTR_LIT(json, "\",\"lang\":\"");
  json = bstr_append_json_escaped(json, eff_lang);
  json = BSTR_LIT(json, "\",\"login\":\"");
  json = bstr_append_json_escaped(json, cfg->comment_login[0] ? cfg->comment_login : "enable");
  json = BSTR_LIT(json, "\",\"pageview\":");
  json = BSTR_CSTR(json, cfg->comment_pageview ? "true" : "false");
  if (cfg->comment_emoji[0]) {
    json = BSTR_LIT(json, ",\"emoji\":[");
    json = bstr_append_json_str_list(json, cfg->comment_emoji);
    json = BSTR_LIT(json, "]");
  }
  json = BSTR_LIT(json, "}");
  out = bstr_append_html_escaped(out, json, fio_bstr_len(json));
  fio_bstr_free(json);
  return out;
}

static char *append_analytics_head(char *out, const blog_config_s *cfg) {
  if (is_safe_analytics_id(cfg->ga_id)) {
    out = BSTR_LIT(out, "<script async src=\"https://www.googletagmanager.com/gtag/js?id=");
    out = BSTR_CSTR(out, cfg->ga_id);
    out = BSTR_LIT(out, "\"></script>\n<script>window.dataLayer=window.dataLayer||[];"
                        "function gtag(){dataLayer.push(arguments);}"
                        "gtag('js',new Date());gtag('config','");
    out = BSTR_CSTR(out, cfg->ga_id);
    out = BSTR_LIT(out, "');</script>\n");
  }
  if (is_safe_analytics_id(cfg->clarity_id)) {
    out = BSTR_LIT(out, "<script>(function(c,l,a,r,i,t,y){c[a]=c[a]||function(){"
                        "(c[a].q=c[a].q||[]).push(arguments)};"
                        "t=l.createElement(r);t.async=1;t.src=\"https://www.clarity.ms/tag/\"+i;"
                        "y=l.getElementsByTagName(r)[0];y.parentNode.insertBefore(t,y);"
                        "})(window,document,\"clarity\",\"script\",\"");
    out = BSTR_CSTR(out, cfg->clarity_id);
    out = BSTR_LIT(out, "\");</script>\n");
  }
  return out;
}

static char *append_search_toggle(char *out, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<button type=\"button\" id=\"search-toggle\" class=\"search-toggle\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->search_aria);
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, tr->search_aria);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"14\" height=\"14\" viewBox=\"0 0 16 16\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<circle cx=\"7\" cy=\"7\" r=\"4.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "<path d=\"M10.75 10.75L14 14\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\"></path>"
      "</svg></button>");
  return out;
}

static char *append_music_toggle(char *out, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<button type=\"button\" id=\"music-toggle\" class=\"music-toggle\" "
                      "aria-expanded=\"false\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->music_aria);
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, tr->music_aria);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"14\" height=\"14\" viewBox=\"0 0 16 16\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<path d=\"M6.5 11.75V4.25L13 2.75V10.25\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "<circle cx=\"4.75\" cy=\"11.75\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "<circle cx=\"11.25\" cy=\"10.25\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "</svg></button>");
  return out;
}

static char *bstr_append_music_config_attr(char *out, const blog_config_s *cfg) {
  char *json = NULL;
  char vbuf[32];
  snprintf(vbuf, sizeof(vbuf), "%.2f", cfg->music_volume);

  int has_local = cfg->music_local_enabled ? 1 : 0;
  int has_meting = (cfg->music_meting_enabled && cfg->music_meting_api[0] &&
                    cfg->music_meting_id[0])
                       ? 1
                       : 0;
  const char *eff_mode = cfg->music_mode[0] ? cfg->music_mode : "local";
  if (strcmp(eff_mode, "meting") == 0 && !has_meting && has_local)
    eff_mode = "local";
  else if (strcmp(eff_mode, "local") == 0 && !has_local && has_meting)
    eff_mode = "meting";

  json = BSTR_LIT(json, "{\"mode\":\"");
  json = bstr_append_json_escaped(json, eff_mode);
  json = BSTR_LIT(json, "\",\"localEnabled\":");
  json = BSTR_CSTR(json, has_local ? "true" : "false");
  json = BSTR_LIT(json, ",\"metingEnabled\":");
  json = BSTR_CSTR(json, has_meting ? "true" : "false");
  json = BSTR_LIT(json, ",\"playlistUrl\":\"");
  json = bstr_append_json_escaped(json,
                                  cfg->music_playlist_url[0] ? cfg->music_playlist_url
                                                             : "/data/playlist.json");
  json = BSTR_LIT(json, "\",\"volume\":");
  json = BSTR_CSTR(json, vbuf);
  json = BSTR_LIT(json, ",\"playMode\":\"");
  json = bstr_append_json_escaped(json,
                                  cfg->music_play_mode[0] ? cfg->music_play_mode : "random");
  json = BSTR_LIT(json, "\",\"showLyrics\":");
  json = BSTR_CSTR(json, cfg->music_show_lyrics ? "true" : "false");
  json = BSTR_LIT(json, ",\"floatingLyrics\":");
  json = BSTR_CSTR(json, cfg->music_floating_lyrics ? "true" : "false");
  if (has_meting) {
    json = BSTR_LIT(json, ",\"meting\":{\"api\":\"");
    json = bstr_append_json_escaped(json, cfg->music_meting_api);
    json = BSTR_LIT(json, "\",\"server\":\"");
    json = bstr_append_json_escaped(json, cfg->music_meting_server);
    json = BSTR_LIT(json, "\",\"type\":\"");
    json = bstr_append_json_escaped(json, cfg->music_meting_type);
    json = BSTR_LIT(json, "\",\"id\":\"");
    json = bstr_append_json_escaped(json, cfg->music_meting_id);
    if (cfg->music_meting_auth[0]) {
      json = BSTR_LIT(json, "\",\"auth\":\"");
      json = bstr_append_json_escaped(json, cfg->music_meting_auth);
    }
    json = BSTR_LIT(json, "\",\"fallbackApis\":[");
    const char *p = cfg->music_meting_fallbacks;
    int first = 1;
    while (p && *p) {
      const char *nl = strchr(p, '\n');
      size_t len = nl ? (size_t)(nl - p) : strlen(p);
      if (len > 0) {
        char tmp[256];
        if (len >= sizeof(tmp))
          len = sizeof(tmp) - 1;
        memcpy(tmp, p, len);
        tmp[len] = '\0';
        if (!first)
          json = BSTR_LIT(json, ",");
        first = 0;
        json = BSTR_LIT(json, "\"");
        json = bstr_append_json_escaped(json, tmp);
        json = BSTR_LIT(json, "\"");
      }
      if (!nl)
        break;
      p = nl + 1;
    }
    json = BSTR_LIT(json, "]}");
  }
  json = BSTR_LIT(json, "}");

  out = bstr_append_html_escaped(out, json, fio_bstr_len(json));
  fio_bstr_free(json);
  return out;
}

static char *append_theme_toggle(char *out, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<button id=\"theme-toggle\" class=\"theme-toggle\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->theme_aria);
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, tr->theme_aria);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"12\" height=\"12\" viewBox=\"0 0 12 12\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<g><rect width=\"12\" height=\"12\" fill=\"none\"></rect>"
      "<path d=\"M6 0.5C9.03757 0.5 11.5 2.96243 11.5 6C11.5 9.03757 9.03757 11.5 6 11.5C2.96243 11.5 0.5 9.03757 0.5 6C0.5 2.96243 2.96243 0.5 6 0.5ZM6 1.84961C3.70802 1.84961 1.84961 3.70802 1.84961 6C1.84961 8.29198 3.70802 10.1504 6 10.1504V1.84961Z\" fill=\"currentColor\"></path>"
      "</g></svg></button>");
  return out;
}

static char *append_lang_toggle(char *out,
                                const i18n_strings_s *tr,
                                const char *other_path,
                                const char *extra_class) {
  out = BSTR_LIT(out, "<a href=\"");
  out = bstr_append_html_esc_cstr(out, other_path);
  out = BSTR_LIT(out, "\" class=\"");
  out = BSTR_CSTR(out, extra_class);
  out = BSTR_LIT(out, "\" hreflang=\"");
  out = BSTR_CSTR(out, (strcmp(tr->other_code, "en") == 0) ? "en" : "zh-CN");
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, tr->switch_title);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->switch_title);
  out = BSTR_LIT(out, "\">");
  out = bstr_append_html_esc_cstr(out, tr->switch_label);
  out = BSTR_LIT(out, "</a>");
  return out;
}

static char *append_back_button(char *out, blog_lang_e lang, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<a href=\"");
  out = BSTR_CSTR(out, lang_home_path(lang));
  out = BSTR_LIT(
      out,
      "\" class=\"back-button\">"
      "<svg width=\"16\" height=\"16\" viewBox=\"0 0 16 16\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<path d=\"M2.5 6.5H9.5C11.1569 6.5 12.5 7.84315 12.5 9.5V9.5C12.5 11.1569 11.1569 12.5 9.5 12.5H7.5M2.5 6.5L5.5 9.5M2.5 6.5L5.5 3.5\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>");
  out = bstr_append_html_esc_cstr(out, tr->back_index);
  out = BSTR_LIT(out, "</a>");
  return out;
}

static char *append_html_head(char *out,
                              const blog_snapshot_s *snap,
                              blog_lang_e lang,
                              const char *page_title,
                              const char *headline,
                              const char *page_desc,
                              const char *canonical_path,
                              const char *zh_path,
                              const char *en_path,
                              const char *og_type,
                              const char *pub_date_raw,
                              const char *updated_date_raw,
                              const char *image_url,
                              int is_post,
                              int load_katex,
                              int load_bangumi) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *effective_image = (image_url && image_url[0])
                                    ? image_url
                                    : (cfg->site_og_image[0] ? cfg->site_og_image : NULL);
  const char *modified_date = (updated_date_raw && updated_date_raw[0])
                                  ? updated_date_raw
                                  : pub_date_raw;
  char width_style[160];
  snprintf(width_style,
           sizeof(width_style),
           "max-width: %.2frem; --content-width: %.2frem;",
           cfg->content_width_rem,
           cfg->content_width_rem);

  char width_attr[32];
  snprintf(width_attr, sizeof(width_attr), "%.2frem", cfg->content_width_rem);

  char ver_buf[24];
  snprintf(ver_buf,
           sizeof(ver_buf),
           "%08llx",
           (unsigned long long)(snap->signature & 0xFFFFFFFFULL));

  out = BSTR_LIT(out, "<!DOCTYPE html>\n<html lang=\"");
  out = BSTR_CSTR(out, tr->html_lang);
  out = BSTR_LIT(out, "\">\n<head>\n<meta charset=\"utf-8\">\n"
                      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n");
  out = BSTR_LIT(out, THEME_MANAGER_HEAD);
  out = BSTR_LIT(out, "\n<title>");
  out = bstr_append_html_esc_cstr(out, page_title);
  out = BSTR_LIT(out, "</title>\n<meta name=\"description\" content=\"");
  out = bstr_append_html_esc_cstr(out, page_desc);
  out = BSTR_LIT(out, "\">\n");

  if (!og_type) {
    out = BSTR_LIT(out, "<meta name=\"robots\" content=\"noindex\">\n");
  } else {
    if (canonical_path) {
      out = BSTR_LIT(out, "<link rel=\"canonical\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, canonical_path);
      out = BSTR_LIT(out, "\">\n");
    }
    if (zh_path && en_path) {
      out = BSTR_LIT(out, "<link rel=\"alternate\" hreflang=\"zh-CN\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"en\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, en_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"x-default\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n");
    } else if (zh_path) {
      out = BSTR_LIT(out, "<link rel=\"alternate\" hreflang=\"zh-CN\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"x-default\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n");
    } else if (en_path) {
      out = BSTR_LIT(out, "<link rel=\"alternate\" hreflang=\"en\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, en_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"x-default\" href=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, en_path);
      out = BSTR_LIT(out, "\">\n");
    }
    out = BSTR_LIT(out, "<meta property=\"og:site_name\" content=\"");
    out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
    out = BSTR_LIT(out, "\">\n<meta property=\"og:title\" content=\"");
    out = bstr_append_html_esc_cstr(out, page_title);
    out = BSTR_LIT(out, "\">\n<meta property=\"og:description\" content=\"");
    out = bstr_append_html_esc_cstr(out, page_desc);
    out = BSTR_LIT(out, "\">\n<meta property=\"og:type\" content=\"");
    out = BSTR_CSTR(out, og_type);
    out = BSTR_LIT(out, "\">\n<meta property=\"og:locale\" content=\"");
    out = BSTR_CSTR(out, (lang == BLOG_LANG_EN) ? "en_US" : "zh_CN");
    out = BSTR_LIT(out, "\">\n");
    if (canonical_path) {
      out = BSTR_LIT(out, "<meta property=\"og:url\" content=\"");
      out = bstr_append_site_url(out, cfg->site_url);
      out = bstr_append_html_esc_cstr(out, canonical_path);
      out = BSTR_LIT(out, "\">\n");
    }
    if (effective_image) {
      out = BSTR_LIT(out, "<meta property=\"og:image\" content=\"");
      out = bstr_append_abs_url_html(out, cfg->site_url, effective_image);
      out = BSTR_LIT(out, "\">\n");
    }
    if (pub_date_raw && pub_date_raw[0]) {
      out = BSTR_LIT(out, "<meta property=\"article:published_time\" content=\"");
      out = bstr_append_html_esc_cstr(out, pub_date_raw);
      out = BSTR_LIT(out, "\">\n");
    }
    if (updated_date_raw && updated_date_raw[0]) {
      out = BSTR_LIT(out, "<meta property=\"article:modified_time\" content=\"");
      out = bstr_append_html_esc_cstr(out, updated_date_raw);
      out = BSTR_LIT(out, "\">\n");
    }
    if (is_post && cfg->site_author[0]) {
      out = BSTR_LIT(out, "<meta property=\"article:author\" content=\"");
      out = bstr_append_html_esc_cstr(out, cfg->site_author);
      out = BSTR_LIT(out, "\">\n");
    }
    out = BSTR_LIT(out, "<meta name=\"twitter:card\" content=\"");
    out = BSTR_CSTR(out, effective_image ? "summary_large_image" : "summary");
    out = BSTR_LIT(out, "\">\n<meta name=\"twitter:title\" content=\"");
    out = bstr_append_html_esc_cstr(out, page_title);
    out = BSTR_LIT(out, "\">\n<meta name=\"twitter:description\" content=\"");
    out = bstr_append_html_esc_cstr(out, page_desc);
    out = BSTR_LIT(out, "\">\n");
    if (effective_image) {
      out = BSTR_LIT(out, "<meta name=\"twitter:image\" content=\"");
      out = bstr_append_abs_url_html(out, cfg->site_url, effective_image);
      out = BSTR_LIT(out, "\">\n");
    }

    /* JSON-LD Structured Data (Schema.org WebSite / BlogPosting) */
    out = BSTR_LIT(out, "<script type=\"application/ld+json\">{\"@context\":\"https://schema.org\",\"@type\":\"");
    if (is_post) {
      out = BSTR_LIT(out, "BlogPosting\",\"headline\":\"");
      out = bstr_append_json_ld_escaped(out, (headline && headline[0]) ? headline : page_title);
      out = BSTR_LIT(out, "\",\"description\":\"");
      out = bstr_append_json_ld_escaped(out, page_desc);
      if (canonical_path) {
        out = BSTR_LIT(out, "\",\"url\":\"");
        out = bstr_append_abs_url_json_ld(out, cfg->site_url, canonical_path);
        out = BSTR_LIT(out, "\",\"mainEntityOfPage\":{\"@type\":\"WebPage\",\"@id\":\"");
        out = bstr_append_abs_url_json_ld(out, cfg->site_url, canonical_path);
        out = BSTR_LIT(out, "\"}");
      } else {
        out = BSTR_LIT(out, "\"");
      }
      if (pub_date_raw && pub_date_raw[0]) {
        out = BSTR_LIT(out, ",\"datePublished\":\"");
        out = bstr_append_json_ld_escaped(out, pub_date_raw);
        out = BSTR_LIT(out, "\"");
      }
      if (modified_date && modified_date[0]) {
        out = BSTR_LIT(out, ",\"dateModified\":\"");
        out = bstr_append_json_ld_escaped(out, modified_date);
        out = BSTR_LIT(out, "\"");
      }
      if (effective_image) {
        out = BSTR_LIT(out, ",\"image\":\"");
        out = bstr_append_abs_url_json_ld(out, cfg->site_url, effective_image);
        out = BSTR_LIT(out, "\"");
      }
      out = BSTR_LIT(out, ",\"inLanguage\":\"");
      out = bstr_append_json_ld_escaped(out, tr->html_lang);
      out = BSTR_LIT(out, "\"");
      if (cfg->site_author[0]) {
        out = BSTR_LIT(out, ",\"author\":{\"@type\":\"Person\",\"name\":\"");
        out = bstr_append_json_ld_escaped(out, cfg->site_author);
        out = BSTR_LIT(out, "\"},\"publisher\":{\"@type\":\"Person\",\"name\":\"");
        out = bstr_append_json_ld_escaped(out, cfg->site_author);
        out = BSTR_LIT(out, "\"}");
      }
    } else {
      out = BSTR_LIT(out, "WebSite\",\"name\":\"");
      out = bstr_append_json_ld_escaped(out, cfg_title(cfg, lang));
      out = BSTR_LIT(out, "\",\"description\":\"");
      out = bstr_append_json_ld_escaped(out, page_desc);
      if (canonical_path) {
        out = BSTR_LIT(out, "\",\"url\":\"");
        out = bstr_append_abs_url_json_ld(out, cfg->site_url, canonical_path);
      }
      out = BSTR_LIT(out, "\",\"inLanguage\":\"");
      out = bstr_append_json_ld_escaped(out, tr->html_lang);
      out = BSTR_LIT(out, "\"");
      if (cfg->site_author[0]) {
        out = BSTR_LIT(out, ",\"author\":{\"@type\":\"Person\",\"name\":\"");
        out = bstr_append_json_ld_escaped(out, cfg->site_author);
        out = BSTR_LIT(out, "\"}");
      }
      if (effective_image) {
        out = BSTR_LIT(out, ",\"image\":\"");
        out = bstr_append_abs_url_json_ld(out, cfg->site_url, effective_image);
        out = BSTR_LIT(out, "\"");
      }
    }
    out = BSTR_LIT(out, "}</script>\n");
  }

  out = BSTR_LIT(out, "<link rel=\"icon\" type=\"image/svg+xml\" href=\"/favicon.svg\">\n"
                      "<link rel=\"alternate\" type=\"application/rss+xml\" title=\"RSS\" href=\"");
  out = BSTR_CSTR(out, lang_rss_path(lang));
  out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" type=\"application/atom+xml\" title=\"Atom\" href=\"");
  out = BSTR_CSTR(out, lang_atom_path(lang));
  out = BSTR_LIT(out, "\">\n"
                      "<link rel=\"preload\" href=\"/fonts/Inter.woff2\" as=\"font\" type=\"font/woff2\" crossorigin>\n"
                      "<link rel=\"stylesheet\" href=\"");
  out = BSTR_CSTR(out, snap->assets.fonts_css);
  out = BSTR_LIT(out, "?v=");
  out = BSTR_CSTR(out, ver_buf);
  out = BSTR_LIT(out, "\">\n<link rel=\"stylesheet\" href=\"");
  out = BSTR_CSTR(out, snap->assets.global_css);
  out = BSTR_LIT(out, "?v=");
  out = BSTR_CSTR(out, ver_buf);
  out = BSTR_LIT(out, "\">\n");
  if (is_post) {
    out = BSTR_LIT(out, "<link rel=\"stylesheet\" href=\"");
    out = BSTR_CSTR(out, snap->assets.post_css);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
    out = BSTR_LIT(out, "\">\n");
  }
  if (load_bangumi) {
    out = BSTR_LIT(out, "<link rel=\"stylesheet\" href=\"");
    out = BSTR_CSTR(out, snap->assets.bangumi_css);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
    out = BSTR_LIT(out, "\">\n");
  }
  if (load_katex) {
    out = BSTR_LIT(out, "<link rel=\"stylesheet\" href=\"/vendor/katex/katex.min.css?v=");
    out = BSTR_CSTR(out, ver_buf);
    out = BSTR_LIT(out, "\">\n");
  }
  out = append_analytics_head(out, cfg);
  out = BSTR_LIT(out, "</head>\n<body data-lang=\"");
  out = BSTR_CSTR(out, tr->code);
  out = BSTR_LIT(out, "\" data-copy-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->copy_code);
  out = BSTR_LIT(out, "\" data-centered=\"");
  out = BSTR_CSTR(out, cfg->centered_layout ? "true" : "false");
  out = BSTR_LIT(out, "\" data-content-width=\"");
  out = BSTR_CSTR(out, width_attr);
  out = BSTR_LIT(out, "\" data-fade=\"");
  out = BSTR_CSTR(out, cfg->fade_animation ? "true" : "false");
  out = BSTR_LIT(out, "\" data-toc=\"");
  out = BSTR_CSTR(out, cfg->toc ? "true" : "false");
  out = BSTR_LIT(out, "\" data-copy-code=\"");
  out = BSTR_CSTR(out, cfg->copy_code ? "enabled" : "disabled");
  out = BSTR_LIT(out, "\" data-code-fold=\"");
  out = BSTR_CSTR(out, cfg->code_fold ? "true" : "false");
  {
    char flbuf[16];
    snprintf(flbuf, sizeof(flbuf), "%d", cfg->code_fold_lines > 0 ? cfg->code_fold_lines : 15);
    out = BSTR_LIT(out, "\" data-code-fold-lines=\"");
    out = BSTR_CSTR(out, flbuf);
  }
  out = BSTR_LIT(out, "\" data-image-viewer=\"");
  out = BSTR_CSTR(out, cfg->image_viewer ? "true" : "false");
  out = BSTR_LIT(out, "\" data-search=\"");
  out = BSTR_CSTR(out, cfg->search ? "true" : "false");
  if (cfg->search) {
    out = BSTR_LIT(out, "\" data-js-search=\"");
    out = BSTR_CSTR(out, snap->assets.search_js);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
  }
  out = BSTR_LIT(out, "\" data-music=\"");
  out = BSTR_CSTR(out, cfg->music_enabled ? "true" : "false");
  if (cfg->music_enabled) {
    out = BSTR_LIT(out, "\" data-css-music=\"");
    out = BSTR_CSTR(out, snap->assets.music_css);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
    out = BSTR_LIT(out, "\" data-js-music=\"");
    out = BSTR_CSTR(out, snap->assets.music_js);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
    out = BSTR_LIT(out, "\" data-partial-music=\"");
    out = BSTR_CSTR(out, (lang == BLOG_LANG_EN) ? "/en/partials/music.html?v="
                                                : "/partials/music.html?v=");
    out = BSTR_CSTR(out, ver_buf);
    out = BSTR_LIT(out, "\" data-music-config=\"");
    out = bstr_append_music_config_attr(out, cfg);
  }
  if (snap->dev_mode) {
    out = BSTR_LIT(out, "\" data-hmr=\"true");
  }
  out = BSTR_LIT(out, "\" style=\"");
  out = BSTR_CSTR(out, width_style);
  out = BSTR_LIT(out, "\">\n<div class=\"layout-wrapper\">\n");
  return out;
}

static char *append_header(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *other_path,
                           int is_home) {
  const i18n_strings_s *tr = i18n_get(lang);
  out = BSTR_LIT(out, "<header><nav>");
  if (is_home)
    out = BSTR_LIT(out, "<h1 class=\"site-title\">");
  out = BSTR_LIT(out, "<a href=\"");
  out = BSTR_CSTR(out, lang_home_path(lang));
  out = BSTR_LIT(out, "\">");
  out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</a>");
  if (is_home)
    out = BSTR_LIT(out, "</h1>");
  out = BSTR_LIT(out, "<div class=\"header-actions\">");
  if (cfg->music_enabled)
    out = append_music_toggle(out, tr);
  if (cfg->search)
    out = append_search_toggle(out, tr);
  out = append_lang_toggle(out, tr, other_path, "lang-toggle");
  if (cfg->theme_toggle)
    out = append_theme_toggle(out, tr);
  out = BSTR_LIT(out, "</div></nav></header>\n");
  return out;
}

static int has_non_space(const char *s) {
  if (!s)
    return 0;
  for (; *s; s++) {
    if (*s != ' ' && *s != '\t' && *s != '\r' && *s != '\n')
      return 1;
  }
  return 0;
}

static size_t extract_digits(const char *src, char *dst, size_t dst_cap) {
  if (!src || !dst || dst_cap == 0)
    return 0;
  size_t n = 0;
  for (const char *p = src; *p && n + 1 < dst_cap; p++) {
    if (*p >= '0' && *p <= '9')
      dst[n++] = *p;
  }
  dst[n] = '\0';
  return n;
}

static char *append_footer(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *other_path) {
  if (!cfg->show_footer)
    return out;
  const i18n_strings_s *tr = i18n_get(lang);
  char ybuf[16];
  snprintf(ybuf, sizeof(ybuf), "%d", current_year());
  out = BSTR_LIT(out, "<footer><div class=\"footer-content\">"
                      "<div class=\"copyright\"><span class=\"date\">&copy; ");
  out = BSTR_CSTR(out, ybuf);
  out = BSTR_LIT(out, "</span> ");
  out = bstr_append_html_esc_cstr(out, cfg->site_author);
  out = BSTR_LIT(out, "</div><div class=\"powered-by\">");
  out = append_lang_toggle(out, tr, other_path, "footer-lang");
  if (cfg->bangumi_enabled) {
    out = BSTR_LIT(out, " &middot; <a href=\"");
    out = BSTR_CSTR(out, (lang == BLOG_LANG_EN) ? "/en/bangumi/" : "/bangumi/");
    out = BSTR_LIT(out, "\">");
    out = bstr_append_html_esc_cstr(out, tr->bangumi_label);
    out = BSTR_LIT(out, "</a>");
  }
  out = BSTR_LIT(out, " &middot; <a href=\"");
  out = BSTR_CSTR(out, lang_rss_path(lang));
  out = BSTR_LIT(out, "\">RSS</a> &middot; ");
  out = BSTR_CSTR(out, tr->powered_prefix);
  out = BSTR_LIT(
      out,
      "<a href=\"https://facil.io/\" target=\"_blank\" rel=\"noopener\">facil.io</a> + "
      "<a href=\"https://github.com/the3ash/astro-chiri\" target=\"_blank\" rel=\"noopener\">Chiri</a>");
  out = BSTR_CSTR(out, tr->powered_suffix);
  out = BSTR_LIT(out, "</div></div>");
  int has_icp = has_non_space(cfg->site_icp);
  int has_police = has_non_space(cfg->site_police);
  if (has_icp || has_police) {
    out = BSTR_LIT(out, "<div class=\"footer-beian\">");
    if (has_icp) {
      out = BSTR_LIT(out, "<a href=\"https://beian.miit.gov.cn/\" "
                          "target=\"_blank\" rel=\"noopener noreferrer\">");
      out = bstr_append_html_esc_cstr(out, cfg->site_icp);
      out = BSTR_LIT(out, "</a>");
    }
    if (has_police) {
      char code[64];
      size_t code_len = extract_digits(cfg->site_police, code, sizeof(code));
      out = BSTR_LIT(out, "<a href=\"https://beian.mps.gov.cn/#/query/webSearch");
      if (code_len > 0) {
        out = BSTR_LIT(out, "?code=");
        out = BSTR_CSTR(out, code);
      }
      out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"noopener noreferrer\">");
      out = bstr_append_html_esc_cstr(out, cfg->site_police);
      out = BSTR_LIT(out, "</a>");
    }
    out = BSTR_LIT(out, "</div>");
  }
  out = BSTR_LIT(out, "</footer>\n");
  return out;
}

static char *append_back_to_top(char *out, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<button type=\"button\" id=\"back-to-top\" class=\"back-to-top\" "
                      "aria-hidden=\"true\" tabindex=\"-1\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->back_to_top);
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, tr->back_to_top);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"16\" height=\"16\" viewBox=\"0 0 16 16\" fill=\"none\" "
      "xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<path d=\"M8 12.5V3.5M8 3.5L4 7.5M8 3.5L12 7.5\" stroke=\"currentColor\" "
      "stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg></button>\n");
  return out;
}

static char *append_script_tag(char *out,
                               const char *src,
                               const char *ver,
                               const char *mod_name) {
  out = BSTR_LIT(out, "<script src=\"");
  out = BSTR_CSTR(out, src);
  out = BSTR_LIT(out, "?v=");
  out = BSTR_CSTR(out, ver);
  if (mod_name) {
    out = BSTR_LIT(out, "\" data-chiri-mod=\"");
    out = BSTR_CSTR(out, mod_name);
  }
  return BSTR_LIT(out, "\" defer></script>\n");
}

static char *append_html_tail(char *out,
                              const blog_snapshot_s *snap,
                              blog_lang_e lang,
                              int is_post,
                              unsigned int post_features,
                              int load_bangumi) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  char ver_buf[24];
  snprintf(ver_buf,
           sizeof(ver_buf),
           "%08llx",
           (unsigned long long)(snap->signature & 0xFFFFFFFFULL));
  out = BSTR_LIT(out, "</div>\n");
  out = append_back_to_top(out, tr);
  /* Core runtime must load first so window.Chiri is defined for deferred modules */
  out = append_script_tag(out, snap->assets.chiri_js, ver_buf, NULL);
  if (is_post) {
    out = append_script_tag(out, snap->assets.post_js, ver_buf, "post");
    if ((post_features & BLOG_FEAT_IMAGES) && cfg->image_viewer)
      out = append_script_tag(out, snap->assets.lightbox_js, ver_buf, "lightbox");
    if (post_features & BLOG_FEAT_EMBEDS)
      out = append_script_tag(out, snap->assets.embeds_js, ver_buf, "embeds");
    if (post_features & BLOG_FEAT_FOOTNOTES)
      out = append_script_tag(out, snap->assets.footnotes_js, ver_buf, "footnotes");
    if (post_features & BLOG_FEAT_WIDGETS)
      out = append_script_tag(out, snap->assets.widgets_js, ver_buf, "widgets");
    if ((post_features & BLOG_FEAT_MATH) && cfg->katex)
      out = append_script_tag(out, "/vendor/katex/katex.min.js", ver_buf, NULL);
  }
  if (load_bangumi)
    out = append_script_tag(out, snap->assets.bangumi_js, ver_buf, "bangumi");
  if (snap->dev_mode)
    out = append_script_tag(out, snap->assets.hmr_js, ver_buf, NULL);
  return BSTR_LIT(out, "</body>\n</html>\n");
}

/* *****************************************************************************
Pages
***************************************************************************** */

char *render_home_page(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *about_html = blog_snapshot_about_html(snap, lang);
  const char *self_path = lang_home_path(lang);
  const char *other_path = (lang == BLOG_LANG_EN) ? "/" : "/en/";
  const char *prefix = lang_prefix(lang);

  char *out = NULL;
  out = append_html_head(out,
                         snap,
                         lang,
                         cfg_title(cfg, lang),
                         cfg_title(cfg, lang),
                         cfg_desc(cfg, lang),
                         self_path,
                         "/",
                         "/en/",
                         "website",
                         NULL,
                         NULL,
                         NULL,
                         0,
                         0,
                         0);
  out = BSTR_LIT(out, "<div class=\"page-content\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = append_header(out, cfg, lang, other_path, 1);
  out = BSTR_LIT(out, "</div>\n<main>\n");

  if (about_html && about_html[0]) {
    out = BSTR_LIT(out, "<div class=\"about prose\">\n");
    out = BSTR_CSTR(out, about_html);
    out = BSTR_LIT(out, "</div>\n");
  }

  out = BSTR_LIT(out, "<ul class=\"post-list\">\n");
  size_t shown = 0;
  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!post_visible_for_lang(p, lang))
      continue;
    shown++;
    out = BSTR_LIT(out, "<li><a href=\"");
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/\"><div class=\"post-item");
    if (!cfg->date_on_right)
      out = BSTR_LIT(out, " date-left");
    out = BSTR_LIT(out, "\">");

    if (!cfg->date_on_right) {
      out = BSTR_LIT(out, "<p class=\"date\"><time datetime=\"");
      out = bstr_append_html_esc_cstr(out, p->pub_date_raw);
      out = BSTR_LIT(out, "\">");
      out = bstr_append_formatted_date(out, cfg, p->year, p->month, p->day);
      out = BSTR_LIT(out, "</time></p>");
    }

    out = BSTR_LIT(out, "<p class=\"title\">");
    out = bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</p>");

    if (cfg->date_on_right) {
      if (cfg->dotted_divider)
        out = BSTR_LIT(out, "<div class=\"dotted-divider\"></div>");
      else
        out = BSTR_LIT(out, "<div class=\"divider\"></div>");

      out = BSTR_LIT(out, "<p class=\"date\"><time datetime=\"");
      out = bstr_append_html_esc_cstr(out, p->pub_date_raw);
      out = BSTR_LIT(out, "\">");
      out = bstr_append_formatted_date(out, cfg, p->year, p->month, p->day);
      out = BSTR_LIT(out, "</time></p>");
    }

    out = BSTR_LIT(out, "</div></a></li>\n");
  }
  out = BSTR_LIT(out, "</ul>\n");
  if (shown == 0) {
    out = BSTR_LIT(out, "<p class=\"error-container\">");
    out = bstr_append_html_esc_cstr(out, tr->empty_posts);
    out = BSTR_LIT(out, "</p>\n");
  }
  out = BSTR_LIT(out, "<div class=\"placeholder\"></div>\n");
  out = BSTR_LIT(out, "</main>\n<div>\n");
  out = append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = append_html_tail(out, snap, lang, 0, 0, 0);
  return out;
}

char *render_bangumi_page(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *self_path = (lang == BLOG_LANG_EN) ? "/en/bangumi/" : "/bangumi/";
  const char *other_path = (lang == BLOG_LANG_EN) ? "/bangumi/" : "/en/bangumi/";
  char full_title[256];
  snprintf(full_title,
           sizeof(full_title),
           "%s · %s",
           tr->bangumi_title,
           cfg_title(cfg, lang));

  char *out = NULL;
  out = append_html_head(out,
                         snap,
                         lang,
                         full_title,
                         tr->bangumi_title,
                         tr->bangumi_desc,
                         self_path,
                         "/bangumi/",
                         "/en/bangumi/",
                         "website",
                         NULL,
                         NULL,
                         NULL,
                         0,
                         0,
                         1);
  out = BSTR_LIT(out, "<div class=\"page-content bangumi-page\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = append_header(out, cfg, lang, other_path, 0);
  out = BSTR_LIT(out, "</div>\n<main>\n");
  out = append_back_button(out, lang, tr);
  out = BSTR_LIT(out, "\n<div class=\"bangumi-head\">\n<div class=\"bangumi-head-top\">"
                      "<h1>");
  out = bstr_append_html_esc_cstr(out, tr->bangumi_title);
  out = BSTR_LIT(out, "</h1><div class=\"bangumi-head-meta\">");
  if (cfg->bangumi_user_id[0]) {
    out = BSTR_LIT(out, "<a href=\"https://bgm.tv/user/");
    out = bstr_append_html_esc_cstr(out, cfg->bangumi_user_id);
    out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"noopener noreferrer\" "
                        "class=\"bangumi-source-link\">Bangumi</a>");
  }
  out = BSTR_LIT(out, "</div></div></div>\n"
                      "<div id=\"bangumi-root\" class=\"bangumi-root\" data-user=\"");
  out = bstr_append_html_esc_cstr(out, cfg->bangumi_user_id);
  out = BSTR_LIT(out, "\" data-api=\"");
  out = bstr_append_html_esc_cstr(out, cfg->bangumi_api_url);
  out = BSTR_LIT(out, "\" data-subject=\"");
  out = bstr_append_html_esc_cstr(out, cfg->bangumi_subject_base_url);
  out = BSTR_LIT(out, "\" data-nsfw=\"");
  out = bstr_append_html_esc_cstr(out, cfg->bangumi_nsfw);
  out = BSTR_LIT(out, "\"></div>\n<div class=\"placeholder\"></div>\n</main>\n<div>\n");
  out = append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = append_html_tail(out, snap, lang, 0, 0, 1);
  return out;
}

char *render_music_partial(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  int en = (lang == BLOG_LANG_EN);
  int has_local = cfg->music_local_enabled ? 1 : 0;
  int has_meting = (cfg->music_meting_enabled && cfg->music_meting_api[0] &&
                    cfg->music_meting_id[0])
                       ? 1
                       : 0;

  const char *t_player = en ? "Music player" : "音乐播放器";
  const char *t_no_playing = en ? "Not playing" : "未在播放";
  const char *t_lrc_short = en ? "LRC" : "词";
  const char *t_lrc_title = en ? "Lyrics" : "歌词";
  const char *t_mute = en ? "Mute" : "静音";
  const char *t_mode = en ? "Play mode" : "播放模式";
  const char *t_prev = en ? "Previous" : "上一首";
  const char *t_play = en ? "Play" : "播放";
  const char *t_next = en ? "Next" : "下一首";
  const char *t_list = en ? "Playlist" : "播放列表";
  const char *t_local = en ? "Local" : "本地";
  const char *t_filter = en ? "Filter track or artist…" : "筛选歌曲或歌手…";
  const char *t_no_songs = en ? "Playlist is empty" : "歌单为空";
  const char *t_fl_label = en ? "Floating lyrics" : "悬浮歌词";
  const char *t_fl_close = en ? "Close floating lyrics" : "关闭悬浮歌词";

  char *out = NULL;
  out = BSTR_LIT(out, "<div class=\"music-panel\" id=\"music-panel\" role=\"dialog\" "
                      "aria-modal=\"false\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_player);
  out = BSTR_LIT(out, "\">");

  /* Top row: circular cover + title/artist + lyrics toggle */
  out = BSTR_LIT(
      out,
      "<div class=\"music-top\">"
      "<div class=\"music-cover\">"
      "<img class=\"music-cover-img\" alt=\"\" referrerpolicy=\"strict-origin-when-cross-origin\" decoding=\"async\">"
      "<svg class=\"music-cover-fallback\" width=\"16\" height=\"16\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M6.5 11.75V4.25L13 2.75V10.25\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "<circle cx=\"4.75\" cy=\"11.75\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "<circle cx=\"11.25\" cy=\"10.25\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "</svg></div>"
      "<div class=\"music-meta\">"
      "<div class=\"music-title\">");
  out = bstr_append_html_esc_cstr(out, t_no_playing);
  out = BSTR_LIT(out, "</div><div class=\"music-artist\"></div></div>");

  if (cfg->music_show_lyrics) {
    out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn music-lrc-btn\" "
                        "data-music-act=\"lrc\" title=\"");
    out = bstr_append_html_esc_cstr(out, t_lrc_title);
    out = BSTR_LIT(out, "\" aria-label=\"");
    out = bstr_append_html_esc_cstr(out, t_lrc_title);
    out = BSTR_LIT(out, "\">");
    out = bstr_append_html_esc_cstr(out, t_lrc_short);
    out = BSTR_LIT(out, "</button>");
  }
  out = BSTR_LIT(out, "</div>");

  /* Progress & volume */
  out = BSTR_LIT(
      out,
      "<div class=\"music-progress-wrap\">"
      "<div class=\"music-slider\" data-music-el=\"prog\" role=\"slider\" aria-valuemin=\"0\" aria-valuemax=\"100\" aria-valuenow=\"0\" tabindex=\"0\">"
      "<div class=\"music-slider-track\"><div class=\"music-slider-fill\" data-music-el=\"prog-fill\"></div></div></div>"
      "<div class=\"music-time-row\">"
      "<span data-music-el=\"time\">0:00 / 0:00</span>"
      "<div class=\"music-volume\">"
      "<button type=\"button\" class=\"music-icon-btn music-vol-btn\" data-music-act=\"mute\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_mute);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_mute);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"13\" height=\"13\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M3 6.2H5.6L8.8 3.5V12.5L5.6 9.8H3V6.2Z\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linejoin=\"round\"></path>"
      "<path class=\"vol-wave\" d=\"M11 5.6C11.9 6.5 11.9 9.5 11 10.4\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\"></path>"
      "<path class=\"vol-mute\" d=\"M11 6L13.8 10M13.8 6L11 10\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" style=\"display:none\"></path>"
      "</svg></button>"
      "<div class=\"music-slider music-vol-slider\" data-music-el=\"vol\" role=\"slider\" aria-valuemin=\"0\" aria-valuemax=\"100\" tabindex=\"0\">"
      "<div class=\"music-slider-track\"><div class=\"music-slider-fill\" data-music-el=\"vol-fill\"></div></div></div>"
      "</div></div></div>");

  /* Controls row */
  out = BSTR_LIT(out, "<div class=\"music-controls\">");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"mode\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_mode);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_mode);
  out = BSTR_LIT(
      out,
      "\">"
      "<svg class=\"ico-mode-list\" width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M11.5 2.5L13.5 4.5L11.5 6.5M2.5 7.5V6C2.5 5.17 3.17 4.5 4 4.5H13.5M4.5 13.5L2.5 11.5L4.5 9.5M13.5 8.5V10C13.5 10.83 12.83 11.5 12 11.5H2.5\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>"
      "<svg class=\"ico-mode-one\" width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\" style=\"display:none\">"
      "<path d=\"M11.5 2.5L13.5 4.5L11.5 6.5M2.5 7.5V6C2.5 5.17 3.17 4.5 4 4.5H13.5M4.5 13.5L2.5 11.5L4.5 9.5M13.5 8.5V10C13.5 10.83 12.83 11.5 12 11.5H2.5M8 6.4V9.8M7.1 7.1L8 6.4\" stroke=\"currentColor\" stroke-width=\"1.2\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>"
      "<svg class=\"ico-mode-random\" width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\" style=\"display:none\">"
      "<path d=\"M2.5 4.5H4.8L10.5 11.5H13.5M11.7 9.8L13.5 11.5L11.7 13.2M2.5 11.5H4.8L6.6 9.3M9.1 6.2L10.5 4.5H13.5M11.7 2.8L13.5 4.5L11.7 6.2\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"prev\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_prev);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_prev);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<rect x=\"3.5\" y=\"3.5\" width=\"1.4\" height=\"9\" rx=\"0.6\" fill=\"currentColor\"></rect>"
      "<path d=\"M12.2 3.8L5.8 8L12.2 12.2V3.8Z\" fill=\"currentColor\"></path>"
      "</svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn music-play-btn\" data-music-act=\"play\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_play);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_play);
  out = BSTR_LIT(
      out,
      "\"><svg class=\"ico-play\" width=\"14\" height=\"14\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M5 3.5L12.5 8L5 12.5V3.5Z\" fill=\"currentColor\"></path></svg>"
      "<svg class=\"ico-pause\" width=\"14\" height=\"14\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\" style=\"display:none\">"
      "<rect x=\"4.5\" y=\"3.5\" width=\"2.5\" height=\"9\" rx=\"0.7\" fill=\"currentColor\"></rect>"
      "<rect x=\"9\" y=\"3.5\" width=\"2.5\" height=\"9\" rx=\"0.7\" fill=\"currentColor\"></rect></svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"next\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_next);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_next);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<rect x=\"11.1\" y=\"3.5\" width=\"1.4\" height=\"9\" rx=\"0.6\" fill=\"currentColor\"></rect>"
      "<path d=\"M3.8 3.8L10.2 8L3.8 12.2V3.8Z\" fill=\"currentColor\"></path>"
      "</svg></button>");

  out = BSTR_LIT(out, "<button type=\"button\" class=\"music-icon-btn\" data-music-act=\"list\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_list);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_list);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M2.5 4.5H13.5M2.5 8H13.5M2.5 11.5H9.5\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\"></path>"
      "</svg></button></div>");

  out = BSTR_LIT(out, "<div class=\"music-status\" data-music-el=\"status\"></div>");

  /* Lyrics drawer */
  if (cfg->music_show_lyrics) {
    out = BSTR_LIT(out, "<div class=\"music-drawer\" data-music-el=\"lrc-drawer\">"
                        "<div class=\"music-lyrics-viewport\" data-music-el=\"lrc-viewport\"></div></div>");
  }

  /* Playlist drawer (pre-rendered local tracks when enabled) */
  out = BSTR_LIT(out, "<div class=\"music-drawer\" data-music-el=\"list-drawer\">"
                      "<div class=\"music-list-toolbar\">");
  if (has_local && has_meting) {
    out = BSTR_LIT(out, "<div class=\"music-sources\">"
                        "<button type=\"button\" class=\"music-source-btn is-active\" data-music-src=\"local\">");
    out = bstr_append_html_esc_cstr(out, t_local);
    out = BSTR_LIT(out, "</button>"
                        "<button type=\"button\" class=\"music-source-btn\" data-music-src=\"meting\">Meting</button>"
                        "</div>");
  }
  out = BSTR_LIT(out, "<input type=\"search\" class=\"music-filter\" data-music-el=\"filter\" autocomplete=\"off\" placeholder=\"");
  out = bstr_append_html_esc_cstr(out, t_filter);
  out = BSTR_LIT(out, "\"></div><div class=\"music-playlist\" data-music-el=\"playlist\" role=\"listbox\">");

  if (!has_local) {
    /* Meting-only mode: list is populated dynamically when player opens */
  } else if (snap->music_track_count == 0) {
    out = BSTR_LIT(out, "<div class=\"music-lyrics-empty\">");
    out = bstr_append_html_esc_cstr(out, t_no_songs);
    out = BSTR_LIT(out, "</div>");
  } else {
    char ibuf[24];
    for (size_t i = 0; i < snap->music_track_count; ++i) {
      const blog_music_track_s *tr = &snap->music_tracks[i];
      snprintf(ibuf, sizeof(ibuf), "%zu", i);
      out = BSTR_LIT(out, "<button type=\"button\" class=\"music-track-item\" role=\"option\" aria-selected=\"false\" data-index=\"");
      out = BSTR_CSTR(out, ibuf);
      out = BSTR_LIT(out, "\" data-url=\"");
      out = bstr_append_html_esc_cstr(out, tr->url);
      if (tr->cover && tr->cover[0]) {
        out = BSTR_LIT(out, "\" data-cover=\"");
        out = bstr_append_html_esc_cstr(out, tr->cover);
      }
      if (tr->lrc && tr->lrc[0]) {
        out = BSTR_LIT(out, "\" data-lrc=\"");
        out = bstr_append_html_esc_cstr(out, tr->lrc);
      }
      out = BSTR_LIT(out, "\"><span class=\"music-track-name\">");
      out = bstr_append_html_esc_cstr(out, tr->name);
      out = BSTR_LIT(out, "</span><span class=\"music-track-artist\">");
      out = bstr_append_html_esc_cstr(out, tr->artist);
      out = BSTR_LIT(out, "</span></button>");
    }
  }
  out = BSTR_LIT(out, "</div></div></div>");

  /* Fallback FAB for pages without header #music-toggle (e.g., post pages) */
  out = BSTR_LIT(out, "<button type=\"button\" id=\"music-fab\" class=\"music-fab\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, t_player);
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, t_player);
  out = BSTR_LIT(
      out,
      "\"><svg width=\"15\" height=\"15\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
      "<path d=\"M6.5 11.75V4.25L13 2.75V10.25\" stroke=\"currentColor\" stroke-width=\"1.35\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "<circle cx=\"4.75\" cy=\"11.75\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "<circle cx=\"11.25\" cy=\"10.25\" r=\"1.75\" stroke=\"currentColor\" stroke-width=\"1.35\"></circle>"
      "</svg></button>");

  /* Floating bottom lyrics container */
  if (cfg->music_floating_lyrics) {
    out = BSTR_LIT(out, "<div id=\"floating-lyrics\" class=\"floating-lyrics\" role=\"region\" aria-label=\"");
    out = bstr_append_html_esc_cstr(out, t_fl_label);
    out = BSTR_LIT(out, "\"><div class=\"floating-lyrics-panel\">"
                        "<div class=\"floating-lyrics-viewport\"><div class=\"floating-lyrics-track\"></div></div>"
                        "<button type=\"button\" class=\"floating-lyrics-close\" aria-label=\"");
    out = bstr_append_html_esc_cstr(out, t_fl_close);
    out = BSTR_LIT(out, "\" title=\"");
    out = bstr_append_html_esc_cstr(out, t_fl_close);
    out = BSTR_LIT(
        out,
        "\"><svg width=\"13\" height=\"13\" viewBox=\"0 0 16 16\" fill=\"none\" aria-hidden=\"true\">"
        "<path d=\"M4 4L12 12M12 4L4 12\" stroke=\"currentColor\" stroke-width=\"1.4\" stroke-linecap=\"round\"></path>"
        "</svg></button></div></div>");
  }
  return out;
}

char *render_post_page(const blog_snapshot_s *snap,
                       const blog_post_s *post,
                       blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  int use_katex = (cfg->katex && post->has_math) ? 1 : 0;
  char full_title[320];
  snprintf(full_title, sizeof(full_title), "%s · %s", post->title, cfg_title(cfg, lang));

  char zh_path[256];
  char en_path[256];
  snprintf(zh_path, sizeof(zh_path), "/%s/", post->slug);
  snprintf(en_path, sizeof(en_path), "/en/%s/", post->slug);
  int has_zh = (post->lang_mask & 1u) != 0;
  int has_en = (post->lang_mask & 2u) != 0;
  const char *canonical_path = (lang == BLOG_LANG_EN)
                                   ? (has_en ? en_path : zh_path)
                                   : (has_zh ? zh_path : en_path);
  const char *other_path = (lang == BLOG_LANG_EN) ? zh_path : en_path;

  const char *desc = (post->description && post->description[0])
                         ? post->description
                         : cfg_desc(cfg, lang);

  char *out = NULL;
  out = append_html_head(out,
                         snap,
                         lang,
                         full_title,
                         post->title,
                         desc,
                         canonical_path,
                         has_zh ? zh_path : NULL,
                         has_en ? en_path : NULL,
                         "article",
                         post->pub_date_raw,
                         post->updated_date_raw,
                         post->image,
                         1,
                         use_katex,
                         0);
  out = BSTR_LIT(out, "<div class=\"post-container\">\n<main>\n<div class=\"prose\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n");
  out = append_back_button(out, lang, tr);
  out = BSTR_LIT(out, "\n");

  if (cfg->toc && post->toc_count > 0) {
    out = BSTR_LIT(out, "<div class=\"toc-container\" id=\"toc\"><nav class=\"toc-nav\" aria-label=\"");
    out = bstr_append_html_esc_cstr(out, tr->toc_aria);
    out = BSTR_LIT(out, "\"><ul class=\"toc-list\" id=\"toc-list\">"
                        "<li class=\"toc-item toc-level-0\">"
                        "<a href=\"#\" class=\"toc-link toc-title\" data-text=\"");
    out = bstr_append_html_esc_cstr(out, tr->back_to_top);
    out = BSTR_LIT(out, "\">");
    out = bstr_append_html_esc_cstr(out, tr->back_to_top);
    out = BSTR_LIT(out, "</a></li>");
    for (size_t i = 0; i < post->toc_count; ++i) {
      const blog_toc_item_s *item = &post->toc[i];
      char li_open[48];
      snprintf(li_open, sizeof(li_open), "<li class=\"toc-item toc-level-%d\">", item->level);
      out = BSTR_CSTR(out, li_open);
      out = BSTR_LIT(out, "<a href=\"#");
      out = bstr_append_html_esc_cstr(out, item->id);
      out = BSTR_LIT(out, "\" class=\"toc-link\" data-text=\"");
      out = bstr_append_html_esc_cstr(out, item->text);
      out = BSTR_LIT(out, "\">");
      out = bstr_append_html_esc_cstr(out, item->text);
      out = BSTR_LIT(out, "</a></li>");
    }
    out = BSTR_LIT(out, "</ul></nav></div>\n");
  }

  out = BSTR_LIT(out, "<div class=\"title\">\n<h1>");
  out = bstr_append_html_esc_cstr(out, post->title);
  out = BSTR_LIT(out, "</h1>\n<div class=\"date\"><time datetime=\"");
  out = bstr_append_html_esc_cstr(out, post->pub_date_raw);
  out = BSTR_LIT(out, "\">");
  out = bstr_append_formatted_date(out, cfg, post->year, post->month, post->day);
  out = BSTR_LIT(out, "</time>");

  if (cfg->reading_time && post->reading_minutes > 0) {
    char rt_text[64];
    snprintf(rt_text, sizeof(rt_text), tr->reading_fmt, post->reading_minutes);
    out = BSTR_LIT(out, "<span class=\"reading-time\"><span class=\"separator\">&middot;</span>");
    out = bstr_append_html_esc_cstr(out, rt_text);
    out = BSTR_LIT(out, "</span>");
  }

  int show_cover = (cfg->cover_image && post->has_cover && post->image && post->image[0]) ? 1 : 0;
  out = BSTR_LIT(out, "</div>\n</div>\n");
  if (show_cover) {
    out = BSTR_LIT(out, "<figure class=\"post-cover\"><img src=\"");
    out = bstr_append_html_esc_cstr(out, post->image);
    out = BSTR_LIT(out, "\" alt=\"");
    out = bstr_append_html_esc_cstr(out, post->title);
    out = BSTR_LIT(out, "\" loading=\"eager\" decoding=\"async\" data-preview=\"true\" referrerpolicy=\"strict-origin-when-cross-origin\"></figure>\n");
  }
  out = BSTR_LIT(out, "<article class=\"content\">\n");
  if (post->html)
    out = BSTR_CSTR(out, post->html);
  out = BSTR_LIT(out, "\n</article>\n");

  if (cfg->license_enabled && cfg->license_name[0]) {
    out = BSTR_LIT(out, "<aside class=\"post-license\" aria-label=\"");
    out = bstr_append_html_esc_cstr(out, tr->license_label);
    out = BSTR_LIT(out, "\">");
    if (cfg->site_author[0]) {
      out = BSTR_LIT(out, "<div class=\"post-license-row\"><span class=\"post-license-key\">");
      out = bstr_append_html_esc_cstr(out, tr->license_author);
      out = BSTR_LIT(out, "</span><span class=\"post-license-val\">");
      out = bstr_append_html_esc_cstr(out, cfg->site_author);
      out = BSTR_LIT(out, "</span></div>");
    }
    out = BSTR_LIT(out, "<div class=\"post-license-row\"><span class=\"post-license-key\">");
    out = bstr_append_html_esc_cstr(out, tr->license_label);
    out = BSTR_LIT(out, "</span><span class=\"post-license-val\">");
    out = bstr_append_html_esc_cstr(out, tr->license_note);
    if (cfg->license_url[0]) {
      out = BSTR_LIT(out, "<a href=\"");
      out = bstr_append_html_esc_cstr(out, cfg->license_url);
      out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"license noopener noreferrer\">");
      out = bstr_append_html_esc_cstr(out, cfg->license_name);
      out = BSTR_LIT(out, "</a>");
    } else {
      out = bstr_append_html_esc_cstr(out, cfg->license_name);
    }
    out = BSTR_LIT(out, "</span></div></aside>\n");
  }

  /* Previous / Next internal navigation for crawlable link equity & UX */
  const blog_post_s *prev_post = NULL;
  const blog_post_s *next_post = NULL;
  int seen_cur = 0;
  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *cand = &snap->posts[i];
    if (!post_visible_for_lang(cand, lang))
      continue;
    if (cand->slug_len == post->slug_len &&
        memcmp(cand->slug, post->slug, post->slug_len) == 0) {
      seen_cur = 1;
      continue;
    }
    if (!seen_cur) {
      prev_post = cand;
    } else {
      next_post = cand;
      break;
    }
  }
  if (prev_post || next_post) {
    const char *prefix = lang_prefix(lang);
    out = BSTR_LIT(out, "<nav class=\"post-nav\" aria-label=\"");
    out = bstr_append_html_esc_cstr(out, tr->post_nav_aria);
    out = BSTR_LIT(out, "\">");
    if (prev_post) {
      out = BSTR_LIT(out, "<a class=\"post-nav-link post-nav-prev\" href=\"");
      out = BSTR_CSTR(out, prefix);
      out = BSTR_LIT(out, "/");
      out = bstr_append_html_esc_cstr(out, prev_post->slug);
      out = BSTR_LIT(out, "/\"><span class=\"post-nav-label\">&larr; ");
      out = bstr_append_html_esc_cstr(out, tr->prev_post);
      out = BSTR_LIT(out, "</span><span class=\"post-nav-title\">");
      out = bstr_append_html_esc_cstr(out, prev_post->title);
      out = BSTR_LIT(out, "</span></a>");
    } else {
      out = BSTR_LIT(out, "<span></span>");
    }
    if (next_post) {
      out = BSTR_LIT(out, "<a class=\"post-nav-link post-nav-next\" href=\"");
      out = BSTR_CSTR(out, prefix);
      out = BSTR_LIT(out, "/");
      out = bstr_append_html_esc_cstr(out, next_post->slug);
      out = BSTR_LIT(out, "/\"><span class=\"post-nav-label\">");
      out = bstr_append_html_esc_cstr(out, tr->next_post);
      out = BSTR_LIT(out, " &rarr;</span><span class=\"post-nav-title\">");
      out = bstr_append_html_esc_cstr(out, next_post->title);
      out = BSTR_LIT(out, "</span></a>");
    }
    out = BSTR_LIT(out, "</nav>\n");
  }

  if (cfg->comment_enabled &&
      strcmp(cfg->comment_provider, "waline") == 0 &&
      cfg->comment_server_url[0]) {
    out = BSTR_LIT(out, "<section id=\"waline-comments\" class=\"waline-section\" data-waline-config=\"");
    out = bstr_append_waline_config_attr(out, cfg, lang);
    out = BSTR_LIT(out, "\"></section>\n");
  }

  out = BSTR_LIT(out, "</div>\n</main>\n");
  out = append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n");
  unsigned int eff_features = post->features | (show_cover ? BLOG_FEAT_IMAGES : 0u);
  out = append_html_tail(out, snap, lang, 1, eff_features, 0);
  return out;
}

char *render_404_page(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *other_path = (lang == BLOG_LANG_EN) ? "/" : "/en/";
  char full_title[256];
  snprintf(full_title, sizeof(full_title), "%s · %s", tr->not_found_title, cfg_title(cfg, lang));

  char *out = NULL;
  out = append_html_head(out,
                         snap,
                         lang,
                         full_title,
                         NULL,
                         tr->not_found_text,
                         NULL,
                         NULL,
                         NULL,
                         NULL,
                         NULL,
                         NULL,
                         NULL,
                         0,
                         0,
                         0);
  out = BSTR_LIT(out, "<div class=\"page-content\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = append_header(out, cfg, lang, other_path, 0);
  out = BSTR_LIT(out, "</div>\n<main>\n<p class=\"error-container\">");
  out = bstr_append_html_esc_cstr(out, tr->not_found_text);
  out = BSTR_LIT(out, "</p>\n</main>\n<div>\n");
  out = append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = append_html_tail(out, snap, lang, 0, 0, 0);
  return out;
}

/* *****************************************************************************
RSS 2.0, Atom 1.0, JSON API, robots.txt, and sitemap.xml
***************************************************************************** */

char *render_rss_feed(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const char *prefix = lang_prefix(lang);
  char *out = NULL;
  out = BSTR_LIT(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<rss version=\"2.0\">\n<channel>\n<title>");
  out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</title>\n<link>");
  out = bstr_append_site_url(out, cfg->site_url);
  out = BSTR_CSTR(out, lang_home_path(lang));
  out = BSTR_LIT(out, "</link>\n<description>");
  out = bstr_append_html_esc_cstr(out, cfg_desc(cfg, lang));
  out = BSTR_LIT(out, "</description>\n");

  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!post_visible_for_lang(p, lang))
      continue;
    out = BSTR_LIT(out, "<item>\n<title>");
    out = bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</title>\n<link>");
    out = bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</link>\n<guid>");
    out = bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</guid>\n<description>");
    out = bstr_append_html_esc_cstr(out, p->description[0] ? p->description : p->title);
    out = BSTR_LIT(out, "</description>\n<pubDate>");
    out = bstr_append_rfc822_date(out, p->year, p->month, p->day);
    out = BSTR_LIT(out, "</pubDate>\n</item>\n");
  }
  out = BSTR_LIT(out, "</channel>\n</rss>\n");
  return out;
}

char *render_atom_feed(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const char *prefix = lang_prefix(lang);
  char *out = NULL;
  out = BSTR_LIT(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<feed xmlns=\"http://www.w3.org/2005/Atom\">\n<title>");
  out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</title>\n<id>");
  out = bstr_append_site_url(out, cfg->site_url);
  out = BSTR_CSTR(out, lang_home_path(lang));
  out = BSTR_LIT(out, "</id>\n<link href=\"");
  out = bstr_append_site_url(out, cfg->site_url);
  out = BSTR_CSTR(out, lang_home_path(lang));
  out = BSTR_LIT(out, "\"/>\n");

  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!post_visible_for_lang(p, lang))
      continue;
    out = BSTR_LIT(out, "<entry>\n<title>");
    out = bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</title>\n<id>");
    out = bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</id>\n<link href=\"");
    out = bstr_append_site_url(out, cfg->site_url);
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/\"/>\n<updated>");
    out = bstr_append_html_esc_cstr(
        out, (p->updated_date_raw && p->updated_date_raw[0]) ? p->updated_date_raw : p->pub_date_raw);
    out = BSTR_LIT(out, "T00:00:00Z</updated>\n<summary>");
    out = bstr_append_html_esc_cstr(out, p->description[0] ? p->description : p->title);
    out = BSTR_LIT(out, "</summary>\n</entry>\n");
  }
  out = BSTR_LIT(out, "</feed>\n");
  return out;
}

char *render_posts_json(const blog_snapshot_s *snap, blog_lang_e lang) {
  const char *prefix = lang_prefix(lang);
  char *out = BSTR_LIT(NULL, "[");
  size_t emitted = 0;
  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *p = &snap->posts[i];
    if (!post_visible_for_lang(p, lang))
      continue;
    if (emitted > 0)
      out = BSTR_LIT(out, ",");
    emitted++;
    char rbuf[32];
    snprintf(rbuf, sizeof(rbuf), "%d", p->reading_minutes);
    out = BSTR_LIT(out, "{\"slug\":\"");
    out = bstr_append_json_escaped(out, p->slug);
    out = BSTR_LIT(out, "\",\"url\":\"");
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = bstr_append_json_escaped(out, p->slug);
    out = BSTR_LIT(out, "/\",\"lang\":\"");
    out = BSTR_CSTR(out, i18n_get(p->lang)->code);
    out = BSTR_LIT(out, "\",\"title\":\"");
    out = bstr_append_json_escaped(out, p->title);
    out = BSTR_LIT(out, "\",\"pubDate\":\"");
    out = bstr_append_json_escaped(out, p->pub_date_raw);
    out = BSTR_LIT(out, "\",\"description\":\"");
    out = bstr_append_json_escaped(out, p->description);
    out = BSTR_LIT(out, "\",\"readingMinutes\":");
    out = BSTR_CSTR(out, rbuf);
    out = BSTR_LIT(out, "}");
  }
  out = BSTR_LIT(out, "]");
  return out;
}

char *render_robots_txt(const blog_snapshot_s *snap) {
  char *out = BSTR_LIT(NULL, "User-agent: *\nAllow: /\n\nSitemap: ");
  out = bstr_append_site_url_raw(out, snap->config.site_url);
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
  out = bstr_append_site_url(out, site_url);
  out = bstr_append_html_esc_cstr(out, loc_path);
  out = BSTR_LIT(out, "</loc>\n");
  if (lastmod && lastmod[0]) {
    out = BSTR_LIT(out, "<lastmod>");
    out = bstr_append_html_esc_cstr(out, lastmod);
    out = BSTR_LIT(out, "</lastmod>\n");
  }
  if (zh_path && en_path) {
    out = BSTR_LIT(out, "<xhtml:link rel=\"alternate\" hreflang=\"zh-CN\" href=\"");
    out = bstr_append_site_url(out, site_url);
    out = bstr_append_html_esc_cstr(out, zh_path);
    out = BSTR_LIT(out, "\"/>\n<xhtml:link rel=\"alternate\" hreflang=\"en\" href=\"");
    out = bstr_append_site_url(out, site_url);
    out = bstr_append_html_esc_cstr(out, en_path);
    out = BSTR_LIT(out, "\"/>\n<xhtml:link rel=\"alternate\" hreflang=\"x-default\" href=\"");
    out = bstr_append_site_url(out, site_url);
    out = bstr_append_html_esc_cstr(out, zh_path);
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
