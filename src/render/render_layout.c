#include "render_internal.h"

#include <stdio.h>
#include <string.h>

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
      out = render_bstr_append_json_escaped(out, tmp);
      out = BSTR_LIT(out, "\"");
    }
    if (!nl)
      break;
    p = nl + 1;
  }
  return out;
}

char *render_bstr_append_waline_config_attr(char *out, const blog_config_s *cfg, blog_lang_e lang) {
  char *json = NULL;
  const char *eff_lang = (lang == BLOG_LANG_EN) ? "en"
                                                : (cfg->comment_lang[0] ? cfg->comment_lang : "zh-CN");
  json = BSTR_LIT(json, "{\"serverURL\":\"");
  json = render_bstr_append_json_escaped(json, cfg->comment_server_url);
  json = BSTR_LIT(json, "\",\"lang\":\"");
  json = render_bstr_append_json_escaped(json, eff_lang);
  json = BSTR_LIT(json, "\",\"login\":\"");
  json = render_bstr_append_json_escaped(json, cfg->comment_login[0] ? cfg->comment_login : "enable");
  json = BSTR_LIT(json, "\",\"pageview\":");
  json = BSTR_CSTR(json, cfg->comment_pageview ? "true" : "false");
  if (cfg->comment_emoji[0]) {
    json = BSTR_LIT(json, ",\"emoji\":[");
    json = bstr_append_json_str_list(json, cfg->comment_emoji);
    json = BSTR_LIT(json, "]");
  }
  json = BSTR_LIT(json, "}");
  out = blog_bstr_append_html_escaped(out, json, fio_bstr_len(json));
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
  out = blog_bstr_append_html_esc_cstr(out, tr->search_aria);
  out = BSTR_LIT(out, "\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->search_aria);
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
  out = blog_bstr_append_html_esc_cstr(out, tr->music_aria);
  out = BSTR_LIT(out, "\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->music_aria);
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
  json = render_bstr_append_json_escaped(json, eff_mode);
  json = BSTR_LIT(json, "\",\"localEnabled\":");
  json = BSTR_CSTR(json, has_local ? "true" : "false");
  json = BSTR_LIT(json, ",\"metingEnabled\":");
  json = BSTR_CSTR(json, has_meting ? "true" : "false");
  json = BSTR_LIT(json, ",\"playlistUrl\":\"");
  json = render_bstr_append_json_escaped(json,
                                  cfg->music_playlist_url[0] ? cfg->music_playlist_url
                                                             : "/data/playlist.json");
  json = BSTR_LIT(json, "\",\"volume\":");
  json = BSTR_CSTR(json, vbuf);
  json = BSTR_LIT(json, ",\"playMode\":\"");
  json = render_bstr_append_json_escaped(json,
                                  cfg->music_play_mode[0] ? cfg->music_play_mode : "random");
  json = BSTR_LIT(json, "\",\"showLyrics\":");
  json = BSTR_CSTR(json, cfg->music_show_lyrics ? "true" : "false");
  json = BSTR_LIT(json, ",\"floatingLyrics\":");
  json = BSTR_CSTR(json, cfg->music_floating_lyrics ? "true" : "false");
  if (has_meting) {
    json = BSTR_LIT(json, ",\"meting\":{\"api\":\"");
    json = render_bstr_append_json_escaped(json, cfg->music_meting_api);
    json = BSTR_LIT(json, "\",\"server\":\"");
    json = render_bstr_append_json_escaped(json, cfg->music_meting_server);
    json = BSTR_LIT(json, "\",\"type\":\"");
    json = render_bstr_append_json_escaped(json, cfg->music_meting_type);
    json = BSTR_LIT(json, "\",\"id\":\"");
    json = render_bstr_append_json_escaped(json, cfg->music_meting_id);
    if (cfg->music_meting_auth[0]) {
      json = BSTR_LIT(json, "\",\"auth\":\"");
      json = render_bstr_append_json_escaped(json, cfg->music_meting_auth);
    }
    json = BSTR_LIT(json, "\",\"fallbackApis\":[");
    json = bstr_append_json_str_list(json, cfg->music_meting_fallbacks);
    json = BSTR_LIT(json, "]}");
  }
  json = BSTR_LIT(json, "}");

  out = blog_bstr_append_html_escaped(out, json, fio_bstr_len(json));
  fio_bstr_free(json);
  return out;
}

static char *append_theme_toggle(char *out, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<button id=\"theme-toggle\" class=\"theme-toggle\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->theme_aria);
  out = BSTR_LIT(out, "\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->theme_aria);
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
  out = blog_bstr_append_html_esc_cstr(out, other_path);
  out = BSTR_LIT(out, "\" class=\"");
  out = BSTR_CSTR(out, extra_class);
  out = BSTR_LIT(out, "\" hreflang=\"");
  out = BSTR_CSTR(out, (strcmp(tr->other_code, "en") == 0) ? "en" : "zh-CN");
  out = BSTR_LIT(out, "\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->switch_title);
  out = BSTR_LIT(out, "\" aria-label=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->switch_title);
  out = BSTR_LIT(out, "\">");
  out = blog_bstr_append_html_esc_cstr(out, tr->switch_label);
  out = BSTR_LIT(out, "</a>");
  return out;
}

char *render_append_back_button(char *out, blog_lang_e lang, const i18n_strings_s *tr) {
  out = BSTR_LIT(out, "<a href=\"");
  out = BSTR_CSTR(out, render_lang_home_path(lang));
  out = BSTR_LIT(
      out,
      "\" class=\"back-button\">"
      "<svg width=\"16\" height=\"16\" viewBox=\"0 0 16 16\" fill=\"none\" xmlns=\"http://www.w3.org/2000/svg\" aria-hidden=\"true\">"
      "<path d=\"M2.5 6.5H9.5C11.1569 6.5 12.5 7.84315 12.5 9.5V9.5C12.5 11.1569 11.1569 12.5 9.5 12.5H7.5M2.5 6.5L5.5 9.5M2.5 6.5L5.5 3.5\" stroke=\"currentColor\" stroke-width=\"1.25\" stroke-linecap=\"round\" stroke-linejoin=\"round\"></path>"
      "</svg>");
  out = blog_bstr_append_html_esc_cstr(out, tr->back_index);
  out = BSTR_LIT(out, "</a>");
  return out;
}

char *render_append_html_head(char *out,
                              const blog_snapshot_s *snap,
                              blog_lang_e lang,
                              const render_head_opts_s *opts) {
  const char *page_title = opts->page_title;
  const char *headline = opts->headline;
  const char *page_desc = opts->page_desc;
  const char *canonical_path = opts->canonical_path;
  const char *zh_path = opts->zh_path;
  const char *en_path = opts->en_path;
  const char *og_type = opts->og_type;
  const char *pub_date_raw = opts->pub_date_raw;
  const char *updated_date_raw = opts->updated_date_raw;
  const char *image_url = opts->image_url;
  int is_post = opts->is_post;
  int load_katex = opts->load_katex;
  int load_bangumi = opts->load_bangumi;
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
  out = blog_bstr_append_html_esc_cstr(out, page_title);
  out = BSTR_LIT(out, "</title>\n<meta name=\"description\" content=\"");
  out = blog_bstr_append_html_esc_cstr(out, page_desc);
  out = BSTR_LIT(out, "\">\n");

  if (!og_type) {
    out = BSTR_LIT(out, "<meta name=\"robots\" content=\"noindex\">\n");
  } else {
    if (canonical_path) {
      out = BSTR_LIT(out, "<link rel=\"canonical\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, canonical_path);
      out = BSTR_LIT(out, "\">\n");
    }
    if (zh_path && en_path) {
      out = BSTR_LIT(out, "<link rel=\"alternate\" hreflang=\"zh-CN\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"en\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, en_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"x-default\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n");
    } else if (zh_path) {
      out = BSTR_LIT(out, "<link rel=\"alternate\" hreflang=\"zh-CN\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"x-default\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, zh_path);
      out = BSTR_LIT(out, "\">\n");
    } else if (en_path) {
      out = BSTR_LIT(out, "<link rel=\"alternate\" hreflang=\"en\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, en_path);
      out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" hreflang=\"x-default\" href=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, en_path);
      out = BSTR_LIT(out, "\">\n");
    }
    out = BSTR_LIT(out, "<meta property=\"og:site_name\" content=\"");
    out = blog_bstr_append_html_esc_cstr(out, render_cfg_title(cfg, lang));
    out = BSTR_LIT(out, "\">\n<meta property=\"og:title\" content=\"");
    out = blog_bstr_append_html_esc_cstr(out, page_title);
    out = BSTR_LIT(out, "\">\n<meta property=\"og:description\" content=\"");
    out = blog_bstr_append_html_esc_cstr(out, page_desc);
    out = BSTR_LIT(out, "\">\n<meta property=\"og:type\" content=\"");
    out = BSTR_CSTR(out, og_type);
    out = BSTR_LIT(out, "\">\n<meta property=\"og:locale\" content=\"");
    out = BSTR_CSTR(out, (lang == BLOG_LANG_EN) ? "en_US" : "zh_CN");
    out = BSTR_LIT(out, "\">\n");
    if (canonical_path) {
      out = BSTR_LIT(out, "<meta property=\"og:url\" content=\"");
      out = render_bstr_append_site_url(out, cfg->site_url);
      out = blog_bstr_append_html_esc_cstr(out, canonical_path);
      out = BSTR_LIT(out, "\">\n");
    }
    if (effective_image) {
      out = BSTR_LIT(out, "<meta property=\"og:image\" content=\"");
      out = render_bstr_append_abs_url_html(out, cfg->site_url, effective_image);
      out = BSTR_LIT(out, "\">\n");
    }
    if (pub_date_raw && pub_date_raw[0]) {
      out = BSTR_LIT(out, "<meta property=\"article:published_time\" content=\"");
      out = blog_bstr_append_html_esc_cstr(out, pub_date_raw);
      out = BSTR_LIT(out, "\">\n");
    }
    if (updated_date_raw && updated_date_raw[0]) {
      out = BSTR_LIT(out, "<meta property=\"article:modified_time\" content=\"");
      out = blog_bstr_append_html_esc_cstr(out, updated_date_raw);
      out = BSTR_LIT(out, "\">\n");
    }
    if (is_post && cfg->site_author[0]) {
      out = BSTR_LIT(out, "<meta property=\"article:author\" content=\"");
      out = blog_bstr_append_html_esc_cstr(out, cfg->site_author);
      out = BSTR_LIT(out, "\">\n");
    }
    out = BSTR_LIT(out, "<meta name=\"twitter:card\" content=\"");
    out = BSTR_CSTR(out, effective_image ? "summary_large_image" : "summary");
    out = BSTR_LIT(out, "\">\n<meta name=\"twitter:title\" content=\"");
    out = blog_bstr_append_html_esc_cstr(out, page_title);
    out = BSTR_LIT(out, "\">\n<meta name=\"twitter:description\" content=\"");
    out = blog_bstr_append_html_esc_cstr(out, page_desc);
    out = BSTR_LIT(out, "\">\n");
    if (effective_image) {
      out = BSTR_LIT(out, "<meta name=\"twitter:image\" content=\"");
      out = render_bstr_append_abs_url_html(out, cfg->site_url, effective_image);
      out = BSTR_LIT(out, "\">\n");
    }

    /* JSON-LD Structured Data (Schema.org WebSite / BlogPosting) */
    out = BSTR_LIT(out, "<script type=\"application/ld+json\">{\"@context\":\"https://schema.org\",\"@type\":\"");
    if (is_post) {
      out = BSTR_LIT(out, "BlogPosting\",\"headline\":\"");
      out = render_bstr_append_json_ld_escaped(out, (headline && headline[0]) ? headline : page_title);
      out = BSTR_LIT(out, "\",\"description\":\"");
      out = render_bstr_append_json_ld_escaped(out, page_desc);
      if (canonical_path) {
        out = BSTR_LIT(out, "\",\"url\":\"");
        out = render_bstr_append_abs_url_json_ld(out, cfg->site_url, canonical_path);
        out = BSTR_LIT(out, "\",\"mainEntityOfPage\":{\"@type\":\"WebPage\",\"@id\":\"");
        out = render_bstr_append_abs_url_json_ld(out, cfg->site_url, canonical_path);
        out = BSTR_LIT(out, "\"}");
      } else {
        out = BSTR_LIT(out, "\"");
      }
      if (pub_date_raw && pub_date_raw[0]) {
        out = BSTR_LIT(out, ",\"datePublished\":\"");
        out = render_bstr_append_json_ld_escaped(out, pub_date_raw);
        out = BSTR_LIT(out, "\"");
      }
      if (modified_date && modified_date[0]) {
        out = BSTR_LIT(out, ",\"dateModified\":\"");
        out = render_bstr_append_json_ld_escaped(out, modified_date);
        out = BSTR_LIT(out, "\"");
      }
      if (effective_image) {
        out = BSTR_LIT(out, ",\"image\":\"");
        out = render_bstr_append_abs_url_json_ld(out, cfg->site_url, effective_image);
        out = BSTR_LIT(out, "\"");
      }
      out = BSTR_LIT(out, ",\"inLanguage\":\"");
      out = render_bstr_append_json_ld_escaped(out, tr->html_lang);
      out = BSTR_LIT(out, "\"");
      if (cfg->site_author[0]) {
        out = BSTR_LIT(out, ",\"author\":{\"@type\":\"Person\",\"name\":\"");
        out = render_bstr_append_json_ld_escaped(out, cfg->site_author);
        out = BSTR_LIT(out, "\"},\"publisher\":{\"@type\":\"Person\",\"name\":\"");
        out = render_bstr_append_json_ld_escaped(out, cfg->site_author);
        out = BSTR_LIT(out, "\"}");
      }
    } else {
      out = BSTR_LIT(out, "WebSite\",\"name\":\"");
      out = render_bstr_append_json_ld_escaped(out, render_cfg_title(cfg, lang));
      out = BSTR_LIT(out, "\",\"description\":\"");
      out = render_bstr_append_json_ld_escaped(out, page_desc);
      if (canonical_path) {
        out = BSTR_LIT(out, "\",\"url\":\"");
        out = render_bstr_append_abs_url_json_ld(out, cfg->site_url, canonical_path);
      }
      out = BSTR_LIT(out, "\",\"inLanguage\":\"");
      out = render_bstr_append_json_ld_escaped(out, tr->html_lang);
      out = BSTR_LIT(out, "\"");
      if (cfg->site_author[0]) {
        out = BSTR_LIT(out, ",\"author\":{\"@type\":\"Person\",\"name\":\"");
        out = render_bstr_append_json_ld_escaped(out, cfg->site_author);
        out = BSTR_LIT(out, "\"}");
      }
      if (effective_image) {
        out = BSTR_LIT(out, ",\"image\":\"");
        out = render_bstr_append_abs_url_json_ld(out, cfg->site_url, effective_image);
        out = BSTR_LIT(out, "\"");
      }
    }
    out = BSTR_LIT(out, "}</script>\n");
  }

  {
    const char *fav = cfg->site_favicon[0] ? cfg->site_favicon : "/favicon.svg";
    size_t flen = strlen(fav);
    int is_svg = (flen >= 4 && strcmp(fav + flen - 4, ".svg") == 0);
    out = BSTR_LIT(out, "<link rel=\"icon\"");
    if (is_svg)
      out = BSTR_LIT(out, " type=\"image/svg+xml\"");
    out = BSTR_LIT(out, " href=\"");
    out = blog_bstr_append_html_escaped(out, fav, flen);
    out = BSTR_CSTR(out, is_svg ? "\">\n" : "\" sizes=\"48x48\">\n");
  }
  out = BSTR_LIT(out, "<link rel=\"alternate\" type=\"application/rss+xml\" title=\"RSS\" href=\"");
  out = BSTR_CSTR(out, render_lang_rss_path(lang));
  out = BSTR_LIT(out, "\">\n<link rel=\"alternate\" type=\"application/atom+xml\" title=\"Atom\" href=\"");
  out = BSTR_CSTR(out, render_lang_atom_path(lang));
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
    if (opts->load_post_extras) {
      out = BSTR_LIT(out, "<link rel=\"stylesheet\" href=\"");
      out = BSTR_CSTR(out, snap->assets.post_extras_css);
      out = BSTR_LIT(out, "?v=");
      out = BSTR_CSTR(out, ver_buf);
      out = BSTR_LIT(out, "\">\n");
    }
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
  out = blog_bstr_append_html_esc_cstr(out, tr->copy_code);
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
  if (cfg->image_viewer) {
    out = BSTR_LIT(out, "\" data-css-lightbox=\"");
    out = BSTR_CSTR(out, snap->assets.lightbox_css);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
  }
  out = BSTR_LIT(out, "\" data-search=\"");
  out = BSTR_CSTR(out, cfg->search ? "true" : "false");
  if (cfg->search) {
    out = BSTR_LIT(out, "\" data-css-search=\"");
    out = BSTR_CSTR(out, snap->assets.search_css);
    out = BSTR_LIT(out, "?v=");
    out = BSTR_CSTR(out, ver_buf);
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

char *render_append_header(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *other_path,
                           int is_home) {
  const i18n_strings_s *tr = i18n_get(lang);
  out = BSTR_LIT(out, "<header><nav>");
  if (is_home)
    out = BSTR_LIT(out, "<h1 class=\"site-title\">");
  out = BSTR_LIT(out, "<a href=\"");
  out = BSTR_CSTR(out, render_lang_home_path(lang));
  out = BSTR_LIT(out, "\">");
  out = blog_bstr_append_html_esc_cstr(out, render_cfg_title(cfg, lang));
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

char *render_append_footer(char *out,
                           const blog_config_s *cfg,
                           blog_lang_e lang,
                           const char *other_path) {
  if (!cfg->show_footer)
    return out;
  const i18n_strings_s *tr = i18n_get(lang);
  char ybuf[16];
  snprintf(ybuf, sizeof(ybuf), "%d", render_current_year());
  out = BSTR_LIT(out, "<footer><div class=\"footer-content\">"
                      "<div class=\"copyright\"><span class=\"date\">&copy; ");
  out = BSTR_CSTR(out, ybuf);
  out = BSTR_LIT(out, "</span> ");
  out = blog_bstr_append_html_esc_cstr(out, cfg->site_author);
  out = BSTR_LIT(out, "</div><div class=\"powered-by\">");
  out = append_lang_toggle(out, tr, other_path, "footer-lang");
  if (cfg->bangumi_enabled) {
    out = BSTR_LIT(out, " &middot; <a href=\"");
    out = BSTR_CSTR(out, (lang == BLOG_LANG_EN) ? "/en/bangumi/" : "/bangumi/");
    out = BSTR_LIT(out, "\">");
    out = blog_bstr_append_html_esc_cstr(out, tr->bangumi_label);
    out = BSTR_LIT(out, "</a>");
  }
  out = BSTR_LIT(out, " &middot; <a href=\"");
  out = BSTR_CSTR(out, render_lang_rss_path(lang));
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
      out = blog_bstr_append_html_esc_cstr(out, cfg->site_icp);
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
      out = blog_bstr_append_html_esc_cstr(out, cfg->site_police);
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
  out = blog_bstr_append_html_esc_cstr(out, tr->back_to_top);
  out = BSTR_LIT(out, "\" title=\"");
  out = blog_bstr_append_html_esc_cstr(out, tr->back_to_top);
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

char *render_append_html_tail(char *out,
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
