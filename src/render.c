#include "render.h"

#include <stdio.h>
#include <string.h>
#include <time.h>

#define BSTR_LIT(b, lit) fio_bstr_write((b), (lit), sizeof(lit) - 1)
#define BSTR_CSTR(b, s)  fio_bstr_write((b), (s), strlen(s))

/* *****************************************************************************
Escaping & Date Formatting Helpers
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

/* Should this post appear in the listing for `lang`?
 * Show all posts matching `lang`, plus single-language posts that have no variant in `lang`. */
static int post_visible_for_lang(const blog_store_s *store,
                                 const blog_post_s *p,
                                 blog_lang_e lang) {
  if (p->lang == lang)
    return 1;
  return !blog_store_has_lang_variant(store, p->slug, lang);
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
                                const char *current_path,
                                const char *extra_class) {
  out = BSTR_LIT(out, "<a href=\"");
  out = bstr_append_html_esc_cstr(out, current_path);
  out = BSTR_LIT(out, "?lang=");
  out = BSTR_CSTR(out, tr->other_code);
  out = BSTR_LIT(out, "\" class=\"");
  out = BSTR_CSTR(out, extra_class);
  out = BSTR_LIT(out, "\" title=\"");
  out = bstr_append_html_esc_cstr(out, tr->switch_title);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = bstr_append_html_esc_cstr(out, tr->switch_title);
  out = BSTR_LIT(out, "\">");
  out = bstr_append_html_esc_cstr(out, tr->switch_label);
  out = BSTR_LIT(out, "</a>");
  return out;
}

static char *append_back_button(char *out, const i18n_strings_s *tr) {
  out = BSTR_LIT(
      out,
      "<a href=\"/\" class=\"back-button\">"
      "<svg width=\"16\" height=\"16\" viewBox=\"0 0 16 16\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<path d=\"M2.5 6.5H9.5C11.1569 6.5 12.5 7.84315 12.5 9.5V9.5C12.5 11.1569 11.1569 12.5 9.5 12.5H7.5M2.5 6.5L5.5 9.5M2.5 6.5L5.5 3.5\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>");
  out = bstr_append_html_esc_cstr(out, tr->back_index);
  out = BSTR_LIT(out, "</a>");
  return out;
}

static char *append_html_head(char *out,
                              const blog_config_s *cfg,
                              uint64_t asset_ver,
                              blog_lang_e lang,
                              const char *page_title,
                              const char *page_desc,
                              int load_katex) {
  const i18n_strings_s *tr = i18n_get(lang);
  char width_style[160];
  snprintf(width_style,
           sizeof(width_style),
           "max-width: %.2frem; --content-width: %.2frem;",
           cfg->content_width_rem,
           cfg->content_width_rem);

  char width_attr[32];
  snprintf(width_attr, sizeof(width_attr), "%.2frem", cfg->content_width_rem);

  char ver_buf[24];
  snprintf(ver_buf, sizeof(ver_buf), "%08llx", (unsigned long long)(asset_ver & 0xFFFFFFFFULL));

  out = BSTR_LIT(out, "<!DOCTYPE html>\n<html lang=\"");
  out = BSTR_CSTR(out, tr->html_lang);
  out = BSTR_LIT(out, "\">\n<head>\n<meta charset=\"utf-8\">\n"
                      "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">\n");
  out = BSTR_LIT(out, THEME_MANAGER_HEAD);
  out = BSTR_LIT(out, "\n<title>");
  out = bstr_append_html_esc_cstr(out, page_title);
  out = BSTR_LIT(out, "</title>\n<meta name=\"description\" content=\"");
  out = bstr_append_html_esc_cstr(out, page_desc);
  out = BSTR_LIT(out, "\">\n"
                      "<link rel=\"icon\" type=\"image/svg+xml\" href=\"/favicon.svg\">\n"
                      "<link rel=\"alternate\" type=\"application/rss+xml\" title=\"RSS\" href=\"/rss.xml\">\n"
                      "<link rel=\"alternate\" type=\"application/atom+xml\" title=\"Atom\" href=\"/atom.xml\">\n"
                      "<link rel=\"preload\" href=\"/fonts/Inter.woff2\" as=\"font\" type=\"font/woff2\" crossorigin>\n"
                      "<link rel=\"preload\" href=\"/fonts/Besley-Italic.woff2\" as=\"font\" type=\"font/woff2\" crossorigin>\n"
                      "<link rel=\"stylesheet\" href=\"/css/fonts.css?v=");
  out = BSTR_CSTR(out, ver_buf);
  out = BSTR_LIT(out, "\">\n<link rel=\"stylesheet\" href=\"/css/global.css?v=");
  out = BSTR_CSTR(out, ver_buf);
  out = BSTR_LIT(out, "\">\n<link rel=\"stylesheet\" href=\"/css/post.css?v=");
  out = BSTR_CSTR(out, ver_buf);
  out = BSTR_LIT(out, "\">\n");
  if (load_katex)
    out = BSTR_LIT(out, "<link rel=\"stylesheet\" href=\"/vendor/katex/katex.min.css\">\n");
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
  out = BSTR_LIT(out, "\" data-image-viewer=\"");
  out = BSTR_CSTR(out, cfg->image_viewer ? "true" : "false");
  out = BSTR_LIT(out, "\" style=\"");
  out = BSTR_CSTR(out, width_style);
  out = BSTR_LIT(out, "\">\n<div class=\"layout-wrapper\">\n");
  return out;
}

static char *append_header(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *current_path) {
  const i18n_strings_s *tr = i18n_get(lang);
  out = BSTR_LIT(out, "<header><nav><a href=\"/\">");
  out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</a><div class=\"header-actions\">");
  out = append_lang_toggle(out, tr, current_path, "lang-toggle");
  if (cfg->theme_toggle)
    out = append_theme_toggle(out, tr);
  out = BSTR_LIT(out, "</div></nav></header>\n");
  return out;
}

static char *append_footer(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *current_path) {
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
  out = append_lang_toggle(out, tr, current_path, "footer-lang");
  out = BSTR_LIT(out, " &middot; <a href=\"/rss.xml\">RSS</a> &middot; ");
  out = BSTR_CSTR(out, tr->powered_prefix);
  out = BSTR_LIT(
      out,
      "<a href=\"https://facil.io/\" target=\"_blank\" rel=\"noopener\">facil.io</a> + "
      "<a href=\"https://github.com/the3ash/astro-chiri\" target=\"_blank\" rel=\"noopener\">Chiri</a>");
  out = BSTR_CSTR(out, tr->powered_suffix);
  out = BSTR_LIT(out, "</div></div></footer>\n");
  return out;
}

static char *append_html_tail(char *out, uint64_t asset_ver, int load_katex) {
  char ver_buf[24];
  snprintf(ver_buf, sizeof(ver_buf), "%08llx", (unsigned long long)(asset_ver & 0xFFFFFFFFULL));
  out = BSTR_LIT(out, "</div>\n");
  if (load_katex)
    out = BSTR_LIT(out, "<script src=\"/vendor/katex/katex.min.js\" defer></script>\n");
  out = BSTR_LIT(out, "<script src=\"/js/chiri.js?v=");
  out = BSTR_CSTR(out, ver_buf);
  return BSTR_LIT(out, "\" defer></script>\n</body>\n</html>\n");
}

/* *****************************************************************************
Pages
***************************************************************************** */

char *render_home_page(const blog_store_s *store, blog_lang_e lang) {
  const blog_config_s *cfg = &store->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *about_html = blog_store_about_html(store, lang);

  char *out = NULL;
  out = append_html_head(out, cfg, store->signature, lang, cfg_title(cfg, lang), cfg_desc(cfg, lang), 0);
  out = BSTR_LIT(out, "<div class=\"page-content\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = append_header(out, cfg, lang, "/");
  out = BSTR_LIT(out, "</div>\n<main>\n");

  if (about_html && about_html[0]) {
    out = BSTR_LIT(out, "<div class=\"about prose\">\n");
    out = BSTR_CSTR(out, about_html);
    out = BSTR_LIT(out, "</div>\n");
  }

  out = BSTR_LIT(out, "<ul class=\"post-list\">\n");
  size_t shown = 0;
  for (size_t i = 0; i < store->post_count; ++i) {
    const blog_post_s *p = &store->posts[i];
    if (!post_visible_for_lang(store, p, lang))
      continue;
    shown++;
    out = BSTR_LIT(out, "<li><a href=\"/");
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
  out = append_footer(out, cfg, lang, "/");
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = append_html_tail(out, store->signature, 0);
  return out;
}

char *render_post_page(const blog_store_s *store,
                       const blog_post_s *post,
                       blog_lang_e lang) {
  const blog_config_s *cfg = &store->config;
  const i18n_strings_s *tr = i18n_get(lang);
  int use_katex = (cfg->katex && post->has_math) ? 1 : 0;
  char full_title[320];
  snprintf(full_title, sizeof(full_title), "%s · %s", post->title, cfg_title(cfg, lang));

  char post_path[256];
  snprintf(post_path, sizeof(post_path), "/%s/", post->slug);

  const char *desc = (post->description && post->description[0])
                         ? post->description
                         : cfg_desc(cfg, lang);

  char *out = NULL;
  out = append_html_head(out, cfg, store->signature, lang, full_title, desc, use_katex);
  out = BSTR_LIT(out, "<div class=\"post-container\">\n<main>\n<div class=\"prose\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n");
  out = append_back_button(out, tr);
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

  out = BSTR_LIT(out, "</div>\n</div>\n<article class=\"content\">\n");
  if (post->html)
    out = BSTR_CSTR(out, post->html);
  out = BSTR_LIT(out, "\n</article>\n</div>\n</main>\n");
  out = append_footer(out, cfg, lang, post_path);
  out = BSTR_LIT(out, "</div>\n");
  out = append_html_tail(out, store->signature, use_katex);
  return out;
}

char *render_404_page(const blog_store_s *store, blog_lang_e lang) {
  const blog_config_s *cfg = &store->config;
  const i18n_strings_s *tr = i18n_get(lang);
  char full_title[256];
  snprintf(full_title, sizeof(full_title), "%s · %s", tr->not_found_title, cfg_title(cfg, lang));
  char *out = NULL;
  out = append_html_head(out, cfg, store->signature, lang, full_title, tr->not_found_text, 0);
  out = BSTR_LIT(out, "<div class=\"page-content\">\n");
  out = BSTR_LIT(out, GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = append_header(out, cfg, lang, "/");
  out = BSTR_LIT(out, "</div>\n<main>\n<p class=\"error-container\">");
  out = bstr_append_html_esc_cstr(out, tr->not_found_text);
  out = BSTR_LIT(out, "</p>\n</main>\n<div>\n");
  out = append_footer(out, cfg, lang, "/");
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = append_html_tail(out, store->signature, 0);
  return out;
}

/* *****************************************************************************
RSS 2.0, Atom 1.0, and JSON API
***************************************************************************** */

char *render_rss_feed(const blog_store_s *store, blog_lang_e lang) {
  const blog_config_s *cfg = &store->config;
  char *out = NULL;
  out = BSTR_LIT(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<rss version=\"2.0\">\n<channel>\n<title>");
  out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</title>\n<link>");
  out = bstr_append_html_esc_cstr(out, cfg->site_url);
  out = BSTR_LIT(out, "</link>\n<description>");
  out = bstr_append_html_esc_cstr(out, cfg_desc(cfg, lang));
  out = BSTR_LIT(out, "</description>\n");

  for (size_t i = 0; i < store->post_count; ++i) {
    const blog_post_s *p = &store->posts[i];
    if (!post_visible_for_lang(store, p, lang))
      continue;
    out = BSTR_LIT(out, "<item>\n<title>");
    out = bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</title>\n<link>");
    out = bstr_append_html_esc_cstr(out, cfg->site_url);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</link>\n<guid>");
    out = bstr_append_html_esc_cstr(out, cfg->site_url);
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

char *render_atom_feed(const blog_store_s *store, blog_lang_e lang) {
  const blog_config_s *cfg = &store->config;
  char *out = NULL;
  out = BSTR_LIT(out, "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n"
                      "<feed xmlns=\"http://www.w3.org/2005/Atom\">\n<title>");
  out = bstr_append_html_esc_cstr(out, cfg_title(cfg, lang));
  out = BSTR_LIT(out, "</title>\n<id>");
  out = bstr_append_html_esc_cstr(out, cfg->site_url);
  out = BSTR_LIT(out, "/</id>\n<link href=\"");
  out = bstr_append_html_esc_cstr(out, cfg->site_url);
  out = BSTR_LIT(out, "/\"/>\n");

  for (size_t i = 0; i < store->post_count; ++i) {
    const blog_post_s *p = &store->posts[i];
    if (!post_visible_for_lang(store, p, lang))
      continue;
    out = BSTR_LIT(out, "<entry>\n<title>");
    out = bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</title>\n<id>");
    out = bstr_append_html_esc_cstr(out, cfg->site_url);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/</id>\n<link href=\"");
    out = bstr_append_html_esc_cstr(out, cfg->site_url);
    out = BSTR_LIT(out, "/");
    out = bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/\"/>\n<updated>");
    out = bstr_append_html_esc_cstr(out, p->pub_date_raw);
    out = BSTR_LIT(out, "T00:00:00Z</updated>\n<summary>");
    out = bstr_append_html_esc_cstr(out, p->description[0] ? p->description : p->title);
    out = BSTR_LIT(out, "</summary>\n</entry>\n");
  }
  out = BSTR_LIT(out, "</feed>\n");
  return out;
}

char *render_posts_json(const blog_store_s *store, blog_lang_e lang) {
  char *out = BSTR_LIT(NULL, "[");
  size_t emitted = 0;
  for (size_t i = 0; i < store->post_count; ++i) {
    const blog_post_s *p = &store->posts[i];
    if (!post_visible_for_lang(store, p, lang))
      continue;
    if (emitted > 0)
      out = BSTR_LIT(out, ",");
    emitted++;
    char rbuf[32];
    snprintf(rbuf, sizeof(rbuf), "%d", p->reading_minutes);
    out = BSTR_LIT(out, "{\"slug\":\"");
    out = bstr_append_json_escaped(out, p->slug);
    out = BSTR_LIT(out, "\",\"lang\":\"");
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
