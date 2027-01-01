#include "render_internal.h"

#include <stdio.h>
#include <string.h>

static const char RENDER_GRADIENT_MASK_HTML[] =
    "<div class=\"gradient-mask\" aria-hidden=\"true\">"
    "<div class=\"gradient-mask__blur\"></div>"
    "<div class=\"gradient-mask__background\"></div>"
    "</div>";

char *render_home_page(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *about_html = blog_snapshot_about_html(snap, lang);
  const char *self_path = render_lang_home_path(lang);
  const char *other_path = (lang == BLOG_LANG_EN) ? "/" : "/en/";
  const char *prefix = render_lang_prefix(lang);

  char *out = NULL;
  render_head_opts_s head = {
      .page_title = render_cfg_title(cfg, lang),
      .headline = render_cfg_title(cfg, lang),
      .page_desc = render_cfg_desc(cfg, lang),
      .canonical_path = self_path,
      .zh_path = "/",
      .en_path = "/en/",
      .og_type = "website",
  };
  out = render_append_html_head(out, snap, lang, &head);
  out = BSTR_LIT(out, "<div class=\"page-content\">\n");
  out = BSTR_LIT(out, RENDER_GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = render_append_header(out, cfg, lang, other_path, 1);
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
    if (!render_post_visible_for_lang(p, lang))
      continue;
    shown++;
    out = BSTR_LIT(out, "<li><a href=\"");
    out = BSTR_CSTR(out, prefix);
    out = BSTR_LIT(out, "/");
    out = blog_bstr_append_html_esc_cstr(out, p->slug);
    out = BSTR_LIT(out, "/\"><div class=\"post-item");
    if (!cfg->date_on_right)
      out = BSTR_LIT(out, " date-left");
    out = BSTR_LIT(out, "\">");

    if (!cfg->date_on_right) {
      out = BSTR_LIT(out, "<p class=\"date\"><time datetime=\"");
      out = blog_bstr_append_html_esc_cstr(out, p->pub_date_raw);
      out = BSTR_LIT(out, "\">");
      out = render_bstr_append_formatted_date(out, cfg, p->year, p->month, p->day);
      out = BSTR_LIT(out, "</time></p>");
    }

    out = BSTR_LIT(out, "<p class=\"title\">");
    out = blog_bstr_append_html_esc_cstr(out, p->title);
    out = BSTR_LIT(out, "</p>");

    if (cfg->date_on_right) {
      if (cfg->dotted_divider)
        out = BSTR_LIT(out, "<div class=\"dotted-divider\"></div>");
      else
        out = BSTR_LIT(out, "<div class=\"divider\"></div>");

      out = BSTR_LIT(out, "<p class=\"date\"><time datetime=\"");
      out = blog_bstr_append_html_esc_cstr(out, p->pub_date_raw);
      out = BSTR_LIT(out, "\">");
      out = render_bstr_append_formatted_date(out, cfg, p->year, p->month, p->day);
      out = BSTR_LIT(out, "</time></p>");
    }

    out = BSTR_LIT(out, "</div></a></li>\n");
  }
  out = BSTR_LIT(out, "</ul>\n");
  if (shown == 0) {
    out = BSTR_LIT(out, "<p class=\"error-container\">");
    out = blog_bstr_append_html_esc_cstr(out, tr->empty_posts);
    out = BSTR_LIT(out, "</p>\n");
  }
  out = BSTR_LIT(out, "<div class=\"placeholder\"></div>\n");
  out = BSTR_LIT(out, "</main>\n<div>\n");
  out = render_append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = render_append_html_tail(out, snap, lang, 0, 0, 0);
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
           render_cfg_title(cfg, lang));

  char *out = NULL;
  render_head_opts_s head = {
      .page_title = full_title,
      .headline = tr->bangumi_title,
      .page_desc = tr->bangumi_desc,
      .canonical_path = self_path,
      .zh_path = "/bangumi/",
      .en_path = "/en/bangumi/",
      .og_type = "website",
      .load_bangumi = 1,
  };
  out = render_append_html_head(out, snap, lang, &head);
  out = BSTR_LIT(out, "<div class=\"page-content bangumi-page\">\n");
  out = BSTR_LIT(out, RENDER_GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = render_append_header(out, cfg, lang, other_path, 0);
  out = BSTR_LIT(out, "</div>\n<main>\n");
  out = render_append_back_button(out, lang, tr);
  out = BSTR_LIT(out, "\n<div class=\"bangumi-head\">\n<div class=\"bangumi-head-top\">"
                      "<h1>");
  out = blog_bstr_append_html_esc_cstr(out, tr->bangumi_title);
  out = BSTR_LIT(out, "</h1><div class=\"bangumi-head-meta\">");
  if (cfg->bangumi_user_id[0]) {
    out = BSTR_LIT(out, "<a href=\"https://bgm.tv/user/");
    out = blog_bstr_append_html_esc_cstr(out, cfg->bangumi_user_id);
    out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"noopener noreferrer\" "
                        "class=\"bangumi-source-link\">Bangumi</a>");
  }
  out = BSTR_LIT(out, "</div></div></div>\n"
                      "<div id=\"bangumi-root\" class=\"bangumi-root\" data-user=\"");
  out = blog_bstr_append_html_esc_cstr(out, cfg->bangumi_user_id);
  out = BSTR_LIT(out, "\" data-api=\"");
  out = blog_bstr_append_html_esc_cstr(out, cfg->bangumi_api_url);
  out = BSTR_LIT(out, "\" data-subject=\"");
  out = blog_bstr_append_html_esc_cstr(out, cfg->bangumi_subject_base_url);
  out = BSTR_LIT(out, "\" data-nsfw=\"");
  out = blog_bstr_append_html_esc_cstr(out, cfg->bangumi_nsfw);
  out = BSTR_LIT(out, "\"></div>\n<div class=\"placeholder\"></div>\n</main>\n<div>\n");
  out = render_append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = render_append_html_tail(out, snap, lang, 0, 0, 1);
  return out;
}

char *render_post_page(const blog_snapshot_s *snap,
                       const blog_post_s *post,
                       blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  int use_katex = (cfg->katex && post->has_math) ? 1 : 0;
  char full_title[320];
  snprintf(full_title, sizeof(full_title), "%s · %s", post->title, render_cfg_title(cfg, lang));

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
                         : render_cfg_desc(cfg, lang);

  char *out = NULL;
  render_head_opts_s head = {
      .page_title = full_title,
      .headline = post->title,
      .page_desc = desc,
      .canonical_path = canonical_path,
      .zh_path = has_zh ? zh_path : NULL,
      .en_path = has_en ? en_path : NULL,
      .og_type = "article",
      .pub_date_raw = post->pub_date_raw,
      .updated_date_raw = post->updated_date_raw,
      .image_url = post->image,
      .is_post = 1,
      .load_post_extras = (post->features & BLOG_FEAT_EXTRAS_CSS) ? 1 : 0,
      .load_katex = use_katex,
  };
  out = render_append_html_head(out, snap, lang, &head);
  out = BSTR_LIT(out, "<div class=\"post-container\">\n<main>\n<div class=\"prose\">\n");
  out = BSTR_LIT(out, RENDER_GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n");
  out = render_append_back_button(out, lang, tr);
  out = BSTR_LIT(out, "\n");

  if (cfg->toc && post->toc_count > 0) {
    out = BSTR_LIT(out, "<div class=\"toc-container\" id=\"toc\"><nav class=\"toc-nav\" aria-label=\"");
    out = blog_bstr_append_html_esc_cstr(out, tr->toc_aria);
    out = BSTR_LIT(out, "\"><ul class=\"toc-list\" id=\"toc-list\">"
                        "<li class=\"toc-item toc-level-0\">"
                        "<a href=\"#\" class=\"toc-link toc-title\" data-text=\"");
    out = blog_bstr_append_html_esc_cstr(out, tr->back_to_top);
    out = BSTR_LIT(out, "\">");
    out = blog_bstr_append_html_esc_cstr(out, tr->back_to_top);
    out = BSTR_LIT(out, "</a></li>");
    for (size_t i = 0; i < post->toc_count; ++i) {
      const blog_toc_item_s *item = &post->toc[i];
      char li_open[48];
      snprintf(li_open, sizeof(li_open), "<li class=\"toc-item toc-level-%d\">", item->level);
      out = BSTR_CSTR(out, li_open);
      out = BSTR_LIT(out, "<a href=\"#");
      out = blog_bstr_append_html_esc_cstr(out, item->id);
      out = BSTR_LIT(out, "\" class=\"toc-link\" data-text=\"");
      out = blog_bstr_append_html_esc_cstr(out, item->text);
      out = BSTR_LIT(out, "\">");
      out = blog_bstr_append_html_esc_cstr(out, item->text);
      out = BSTR_LIT(out, "</a></li>");
    }
    out = BSTR_LIT(out, "</ul></nav></div>\n");
  }

  out = BSTR_LIT(out, "<div class=\"title\">\n<h1>");
  out = blog_bstr_append_html_esc_cstr(out, post->title);
  out = BSTR_LIT(out, "</h1>\n<div class=\"date\"><time datetime=\"");
  out = blog_bstr_append_html_esc_cstr(out, post->pub_date_raw);
  out = BSTR_LIT(out, "\">");
  out = render_bstr_append_formatted_date(out, cfg, post->year, post->month, post->day);
  out = BSTR_LIT(out, "</time>");

  if (cfg->reading_time && post->reading_minutes > 0) {
    char rt_text[64];
    snprintf(rt_text, sizeof(rt_text), tr->reading_fmt, post->reading_minutes);
    out = BSTR_LIT(out, "<span class=\"reading-time\"><span class=\"separator\">&middot;</span>");
    out = blog_bstr_append_html_esc_cstr(out, rt_text);
    out = BSTR_LIT(out, "</span>");
  }

  int show_cover = (cfg->cover_image && post->has_cover && post->image && post->image[0]) ? 1 : 0;
  out = BSTR_LIT(out, "</div>\n</div>\n");
  if (show_cover) {
    out = BSTR_LIT(out, "<figure class=\"post-cover\"><img src=\"");
    out = blog_bstr_append_html_esc_cstr(out, post->image);
    out = BSTR_LIT(out, "\" alt=\"");
    out = blog_bstr_append_html_esc_cstr(out, post->title);
    out = BSTR_LIT(out, "\" loading=\"eager\" decoding=\"async\" data-preview=\"true\" referrerpolicy=\"strict-origin-when-cross-origin\"></figure>\n");
  }
  out = BSTR_LIT(out, "<article class=\"content\">\n");
  if (post->html)
    out = BSTR_CSTR(out, post->html);
  out = BSTR_LIT(out, "\n</article>\n");

  if (cfg->license_enabled && cfg->license_name[0]) {
    out = BSTR_LIT(out, "<aside class=\"post-license\" aria-label=\"");
    out = blog_bstr_append_html_esc_cstr(out, tr->license_label);
    out = BSTR_LIT(out, "\">");
    if (cfg->site_author[0]) {
      out = BSTR_LIT(out, "<div class=\"post-license-row\"><span class=\"post-license-key\">");
      out = blog_bstr_append_html_esc_cstr(out, tr->license_author);
      out = BSTR_LIT(out, "</span><span class=\"post-license-val\">");
      out = blog_bstr_append_html_esc_cstr(out, cfg->site_author);
      out = BSTR_LIT(out, "</span></div>");
    }
    out = BSTR_LIT(out, "<div class=\"post-license-row\"><span class=\"post-license-key\">");
    out = blog_bstr_append_html_esc_cstr(out, tr->license_label);
    out = BSTR_LIT(out, "</span><span class=\"post-license-val\">");
    out = blog_bstr_append_html_esc_cstr(out, tr->license_note);
    if (cfg->license_url[0]) {
      out = BSTR_LIT(out, "<a href=\"");
      out = blog_bstr_append_html_esc_cstr(out, cfg->license_url);
      out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"license noopener noreferrer\">");
      out = blog_bstr_append_html_esc_cstr(out, cfg->license_name);
      out = BSTR_LIT(out, "</a>");
    } else {
      out = blog_bstr_append_html_esc_cstr(out, cfg->license_name);
    }
    out = BSTR_LIT(out, "</span></div></aside>\n");
  }

  /* Previous / Next internal navigation for crawlable link equity & UX */
  const blog_post_s *prev_post = NULL;
  const blog_post_s *next_post = NULL;
  int seen_cur = 0;
  for (size_t i = 0; i < snap->post_count; ++i) {
    const blog_post_s *cand = &snap->posts[i];
    if (!render_post_visible_for_lang(cand, lang))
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
    const char *prefix = render_lang_prefix(lang);
    out = BSTR_LIT(out, "<nav class=\"post-nav\" aria-label=\"");
    out = blog_bstr_append_html_esc_cstr(out, tr->post_nav_aria);
    out = BSTR_LIT(out, "\">");
    if (prev_post) {
      out = BSTR_LIT(out, "<a class=\"post-nav-link post-nav-prev\" href=\"");
      out = BSTR_CSTR(out, prefix);
      out = BSTR_LIT(out, "/");
      out = blog_bstr_append_html_esc_cstr(out, prev_post->slug);
      out = BSTR_LIT(out, "/\"><span class=\"post-nav-label\">&larr; ");
      out = blog_bstr_append_html_esc_cstr(out, tr->prev_post);
      out = BSTR_LIT(out, "</span><span class=\"post-nav-title\">");
      out = blog_bstr_append_html_esc_cstr(out, prev_post->title);
      out = BSTR_LIT(out, "</span></a>");
    } else {
      out = BSTR_LIT(out, "<span></span>");
    }
    if (next_post) {
      out = BSTR_LIT(out, "<a class=\"post-nav-link post-nav-next\" href=\"");
      out = BSTR_CSTR(out, prefix);
      out = BSTR_LIT(out, "/");
      out = blog_bstr_append_html_esc_cstr(out, next_post->slug);
      out = BSTR_LIT(out, "/\"><span class=\"post-nav-label\">");
      out = blog_bstr_append_html_esc_cstr(out, tr->next_post);
      out = BSTR_LIT(out, " &rarr;</span><span class=\"post-nav-title\">");
      out = blog_bstr_append_html_esc_cstr(out, next_post->title);
      out = BSTR_LIT(out, "</span></a>");
    }
    out = BSTR_LIT(out, "</nav>\n");
  }

  if (cfg->comment_enabled &&
      strcmp(cfg->comment_provider, "waline") == 0 &&
      cfg->comment_server_url[0]) {
    out = BSTR_LIT(out, "<section id=\"waline-comments\" class=\"waline-section\" data-waline-config=\"");
    out = render_bstr_append_waline_config_attr(out, cfg, lang);
    out = BSTR_LIT(out, "\"></section>\n");
  }

  out = BSTR_LIT(out, "</div>\n</main>\n");
  out = render_append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n");
  unsigned int eff_features = post->features | (show_cover ? BLOG_FEAT_IMAGES : 0u);
  out = render_append_html_tail(out, snap, lang, 1, eff_features, 0);
  return out;
}

char *render_404_page(const blog_snapshot_s *snap, blog_lang_e lang) {
  const blog_config_s *cfg = &snap->config;
  const i18n_strings_s *tr = i18n_get(lang);
  const char *other_path = (lang == BLOG_LANG_EN) ? "/" : "/en/";
  char full_title[256];
  snprintf(full_title, sizeof(full_title), "%s · %s", tr->not_found_title, render_cfg_title(cfg, lang));

  char *out = NULL;
  render_head_opts_s head = {
      .page_title = full_title,
      .page_desc = tr->not_found_text,
  };
  out = render_append_html_head(out, snap, lang, &head);
  out = BSTR_LIT(out, "<div class=\"page-content\">\n");
  out = BSTR_LIT(out, RENDER_GRADIENT_MASK_HTML);
  out = BSTR_LIT(out, "\n<div>\n");
  out = render_append_header(out, cfg, lang, other_path, 0);
  out = BSTR_LIT(out, "</div>\n<main>\n<p class=\"error-container\">");
  out = blog_bstr_append_html_esc_cstr(out, tr->not_found_text);
  out = BSTR_LIT(out, "</p>\n</main>\n<div>\n");
  out = render_append_footer(out, cfg, lang, other_path);
  out = BSTR_LIT(out, "</div>\n</div>\n");
  out = render_append_html_tail(out, snap, lang, 0, 0, 0);
  return out;
}
