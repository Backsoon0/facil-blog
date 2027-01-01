#include "config.h"
#include "fio_runtime.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void copy_str(char *dst, size_t dst_cap, const char *src, size_t src_len) {
  if (!dst || dst_cap == 0)
    return;
  if (!src) {
    dst[0] = '\0';
    return;
  }
  if (src_len >= dst_cap)
    src_len = dst_cap - 1;
  memcpy(dst, src, src_len);
  dst[src_len] = '\0';
}

static void json_read_str(FIOBJ root, const char *path, char *dst, size_t cap) {
  FIOBJ v = fiobj_json_find(root, FIO_STR_INFO1((char *)path));
  if (FIOBJ_TYPE_IS(v, FIOBJ_T_STRING)) {
    fio_str_info_s s = fiobj2cstr(v);
    copy_str(dst, cap, s.buf, s.len);
  }
}

static void json_read_str_list(FIOBJ root, const char *path, char *dst, size_t cap) {
  FIOBJ arr = fiobj_json_find(root, FIO_STR_INFO1((char *)path));
  if (!FIOBJ_TYPE_IS(arr, FIOBJ_T_ARRAY))
    return;
  uint32_t count = fiobj_array_count(arr);
  size_t pos = 0;
  for (uint32_t i = 0; i < count; ++i) {
    FIOBJ item = fiobj_array_get(arr, (int32_t)i);
    if (!FIOBJ_TYPE_IS(item, FIOBJ_T_STRING))
      continue;
    fio_str_info_s s = fiobj2cstr(item);
    if (!s.buf || !s.len)
      continue;
    if (pos + (pos ? 1 : 0) + s.len + 1 >= cap)
      break;
    if (pos > 0)
      dst[pos++] = '\n';
    memcpy(dst + pos, s.buf, s.len);
    pos += s.len;
  }
  dst[pos] = '\0';
}

static void json_read_bool(FIOBJ root, const char *path, bool *out) {
  FIOBJ v = fiobj_json_find(root, FIO_STR_INFO1((char *)path));
  if (FIOBJ_TYPE_IS(v, FIOBJ_T_TRUE))
    *out = true;
  else if (FIOBJ_TYPE_IS(v, FIOBJ_T_FALSE))
    *out = false;
}

static void json_read_width(FIOBJ root, const char *path, double *out) {
  FIOBJ v = fiobj_json_find(root, FIO_STR_INFO1((char *)path));
  if (FIOBJ_IS_INVALID(v) || FIOBJ_TYPE_IS(v, FIOBJ_T_NULL))
    return;
  double val = 0.0;
  if (FIOBJ_TYPE_IS(v, FIOBJ_T_STRING)) {
    fio_str_info_s s = fiobj2cstr(v);
    if (s.buf)
      val = strtod(s.buf, NULL);
  } else {
    val = fiobj2f(v);
  }
  if (val >= 25.0 && val <= 50.0)
    *out = val;
  else if (val > 50.0)
    *out = 50.0;
  else if (val > 0.0)
    *out = 25.0;
}

void blog_config_defaults(blog_config_s *cfg) {
  memset(cfg, 0, sizeof(*cfg));
  copy_str(cfg->site_title, sizeof(cfg->site_title), "CHIRI", 5);
  copy_str(cfg->site_title_en, sizeof(cfg->site_title_en), "", 0);
  copy_str(cfg->site_author, sizeof(cfg->site_author), "Author", 6);
  copy_str(cfg->site_description,
           sizeof(cfg->site_description),
           "一处安静、克制的个人写作空间，由 facil.io 驱动。",
           60);
  copy_str(cfg->site_description_en,
           sizeof(cfg->site_description_en),
           "A calm, minimalist personal blog powered by facil.io in C.",
           58);
  copy_str(cfg->site_url, sizeof(cfg->site_url), "http://localhost:3000", 21);
  cfg->site_og_image[0] = '\0';
  copy_str(cfg->site_language, sizeof(cfg->site_language), "zh-CN", 5);
  cfg->site_icp[0] = '\0';
  cfg->site_police[0] = '\0';

  cfg->content_width_rem = 35.0;
  cfg->centered_layout = true;
  cfg->theme_toggle = true;
  cfg->search = true;
  cfg->dotted_divider = false;
  cfg->show_footer = true;
  cfg->fade_animation = true;

  copy_str(cfg->date_format, sizeof(cfg->date_format), "YYYY-MM-DD", 10);
  copy_str(cfg->date_separator, sizeof(cfg->date_separator), ".", 1);
  cfg->date_on_right = true;

  cfg->reading_time = true;
  cfg->toc = true;
  cfg->copy_code = true;
  cfg->code_fold = true;
  cfg->code_fold_lines = 15;
  cfg->cover_image = true;
  cfg->image_viewer = true;
  cfg->link_card = true;
  cfg->katex = true;

  cfg->bangumi_enabled = false;
  cfg->bangumi_user_id[0] = '\0';
  copy_str(cfg->bangumi_api_url,
           sizeof(cfg->bangumi_api_url),
           "https://api.bgm.tv",
           18);
  copy_str(cfg->bangumi_subject_base_url,
           sizeof(cfg->bangumi_subject_base_url),
           "https://bgm.tv/subject/",
           23);
  copy_str(cfg->bangumi_nsfw, sizeof(cfg->bangumi_nsfw), "hide", 4);

  cfg->music_enabled = false;
  copy_str(cfg->music_mode, sizeof(cfg->music_mode), "local", 5);
  cfg->music_local_enabled = true;
  cfg->music_meting_enabled = false;
  copy_str(cfg->music_playlist_url,
           sizeof(cfg->music_playlist_url),
           "/data/playlist.json",
           19);
  cfg->music_volume = 0.7;
  copy_str(cfg->music_play_mode, sizeof(cfg->music_play_mode), "random", 6);
  cfg->music_show_lyrics = true;
  cfg->music_floating_lyrics = true;
  cfg->music_meting_api[0] = '\0';
  copy_str(cfg->music_meting_server, sizeof(cfg->music_meting_server), "tencent", 7);
  copy_str(cfg->music_meting_type, sizeof(cfg->music_meting_type), "playlist", 8);
  cfg->music_meting_id[0] = '\0';
  cfg->music_meting_auth[0] = '\0';
  cfg->music_meting_fallbacks[0] = '\0';

  cfg->license_enabled = false;
  cfg->license_name[0] = '\0';
  cfg->license_url[0] = '\0';

  cfg->comment_enabled = false;
  cfg->comment_provider[0] = '\0';
  cfg->comment_server_url[0] = '\0';
  copy_str(cfg->comment_lang, sizeof(cfg->comment_lang), "zh-CN", 5);
  copy_str(cfg->comment_login, sizeof(cfg->comment_login), "enable", 6);
  cfg->comment_pageview = true;
  cfg->comment_emoji[0] = '\0';

  cfg->ga_id[0] = '\0';
  cfg->clarity_id[0] = '\0';

  copy_str(cfg->content_dir, sizeof(cfg->content_dir), "content", 7);
  copy_str(cfg->public_dir, sizeof(cfg->public_dir), "public", 6);
}

int blog_config_load(blog_config_s *cfg, const char *json_path) {
  blog_config_defaults(cfg);
  if (!json_path || !json_path[0])
    return 0;

  FILE *fp = fopen(json_path, "rb");
  if (!fp) {
    FIO_LOG_WARNING("Config file '%s' not found; using built-in defaults.",
                    json_path);
    return -1;
  }

  fseek(fp, 0, SEEK_END);
  long sz = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (sz <= 0 || sz > 1024 * 1024) {
    fclose(fp);
    return -1;
  }

  char *buf = (char *)malloc((size_t)sz + 1);
  if (!buf) {
    fclose(fp);
    return -1;
  }
  size_t nread = fread(buf, 1, (size_t)sz, fp);
  fclose(fp);
  buf[nread] = '\0';

  size_t consumed = 0;
  FIOBJ root = fiobj_json_parse2(buf, nread, &consumed);
  free(buf);

  if (FIOBJ_IS_INVALID(root)) {
    FIO_LOG_ERROR("Failed to parse JSON config '%s'; using defaults.",
                  json_path);
    return -1;
  }

  json_read_str(root, "site.title", cfg->site_title, sizeof(cfg->site_title));
  json_read_str(root, "site.titleEn", cfg->site_title_en, sizeof(cfg->site_title_en));
  json_read_str(root, "site.author", cfg->site_author, sizeof(cfg->site_author));
  json_read_str(root,
                "site.description",
                cfg->site_description,
                sizeof(cfg->site_description));
  json_read_str(root,
                "site.descriptionEn",
                cfg->site_description_en,
                sizeof(cfg->site_description_en));
  json_read_str(root, "site.website", cfg->site_url, sizeof(cfg->site_url));
  json_read_str(root, "site.ogImage", cfg->site_og_image, sizeof(cfg->site_og_image));
  json_read_str(root,
                "site.language",
                cfg->site_language,
                sizeof(cfg->site_language));
  json_read_str(root, "site.icp", cfg->site_icp, sizeof(cfg->site_icp));
  json_read_str(root, "site.police", cfg->site_police, sizeof(cfg->site_police));

  json_read_width(root, "general.contentWidth", &cfg->content_width_rem);
  json_read_bool(root, "general.centeredLayout", &cfg->centered_layout);
  json_read_bool(root, "general.themeToggle", &cfg->theme_toggle);
  json_read_bool(root, "general.search", &cfg->search);
  json_read_bool(root, "general.postListDottedDivider", &cfg->dotted_divider);
  json_read_bool(root, "general.footer", &cfg->show_footer);
  json_read_bool(root, "general.fadeAnimation", &cfg->fade_animation);

  json_read_str(root, "date.dateFormat", cfg->date_format, sizeof(cfg->date_format));
  json_read_str(root,
                "date.dateSeparator",
                cfg->date_separator,
                sizeof(cfg->date_separator));
  json_read_bool(root, "date.dateOnRight", &cfg->date_on_right);

  json_read_bool(root, "post.readingTime", &cfg->reading_time);
  json_read_bool(root, "post.toc", &cfg->toc);
  json_read_bool(root, "post.copyCode", &cfg->copy_code);
  json_read_bool(root, "post.codeFold", &cfg->code_fold);
  {
    FIOBJ v = fiobj_json_find(root, FIO_STR_INFO1("post.codeFoldLines"));
    if (FIOBJ_TYPE_IS(v, FIOBJ_T_NUMBER)) {
      int n = (int)fiobj2i(v);
      if (n >= 5 && n <= 200)
        cfg->code_fold_lines = n;
    }
  }
  json_read_bool(root, "post.coverImage", &cfg->cover_image);
  json_read_bool(root, "post.imageViewer", &cfg->image_viewer);
  json_read_bool(root, "post.linkCard", &cfg->link_card);
  json_read_bool(root, "post.katex", &cfg->katex);

  json_read_bool(root, "bangumi.enabled", &cfg->bangumi_enabled);
  json_read_str(root,
                "bangumi.userId",
                cfg->bangumi_user_id,
                sizeof(cfg->bangumi_user_id));
  json_read_str(root,
                "bangumi.apiUrl",
                cfg->bangumi_api_url,
                sizeof(cfg->bangumi_api_url));
  json_read_str(root,
                "bangumi.subjectBaseUrl",
                cfg->bangumi_subject_base_url,
                sizeof(cfg->bangumi_subject_base_url));
  json_read_str(root,
                "bangumi.nsfw",
                cfg->bangumi_nsfw,
                sizeof(cfg->bangumi_nsfw));

  json_read_bool(root, "music.enabled", &cfg->music_enabled);
  json_read_str(root, "music.mode", cfg->music_mode, sizeof(cfg->music_mode));
  json_read_bool(root, "music.localEnabled", &cfg->music_local_enabled);
  json_read_bool(root, "music.metingEnabled", &cfg->music_meting_enabled);
  json_read_str(root,
                "music.playlistUrl",
                cfg->music_playlist_url,
                sizeof(cfg->music_playlist_url));
  {
    FIOBJ v = fiobj_json_find(root, FIO_STR_INFO1("music.volume"));
    if (!FIOBJ_IS_INVALID(v) && !FIOBJ_TYPE_IS(v, FIOBJ_T_NULL)) {
      double vol = fiobj2f(v);
      if (vol >= 0.0 && vol <= 1.0)
        cfg->music_volume = vol;
    }
  }
  json_read_str(root,
                "music.playMode",
                cfg->music_play_mode,
                sizeof(cfg->music_play_mode));
  json_read_bool(root, "music.showLyrics", &cfg->music_show_lyrics);
  json_read_bool(root, "music.floatingLyrics", &cfg->music_floating_lyrics);
  json_read_str(root,
                "music.meting.api",
                cfg->music_meting_api,
                sizeof(cfg->music_meting_api));
  json_read_str(root,
                "music.meting.server",
                cfg->music_meting_server,
                sizeof(cfg->music_meting_server));
  json_read_str(root,
                "music.meting.type",
                cfg->music_meting_type,
                sizeof(cfg->music_meting_type));
  json_read_str(root,
                "music.meting.id",
                cfg->music_meting_id,
                sizeof(cfg->music_meting_id));
  json_read_str(root,
                "music.meting.auth",
                cfg->music_meting_auth,
                sizeof(cfg->music_meting_auth));
  json_read_str_list(root,
                     "music.meting.fallbackApis",
                     cfg->music_meting_fallbacks,
                     sizeof(cfg->music_meting_fallbacks));

  json_read_bool(root, "license.enabled", &cfg->license_enabled);
  json_read_str(root, "license.name", cfg->license_name, sizeof(cfg->license_name));
  json_read_str(root, "license.url", cfg->license_url, sizeof(cfg->license_url));

  json_read_bool(root, "comment.enabled", &cfg->comment_enabled);
  json_read_str(root,
                "comment.provider",
                cfg->comment_provider,
                sizeof(cfg->comment_provider));
  json_read_str(root,
                "comment.serverURL",
                cfg->comment_server_url,
                sizeof(cfg->comment_server_url));
  json_read_str(root, "comment.lang", cfg->comment_lang, sizeof(cfg->comment_lang));
  json_read_str(root, "comment.login", cfg->comment_login, sizeof(cfg->comment_login));
  json_read_bool(root, "comment.pageview", &cfg->comment_pageview);
  json_read_str_list(root,
                     "comment.emoji",
                     cfg->comment_emoji,
                     sizeof(cfg->comment_emoji));

  json_read_str(root,
                "analytics.googleAnalyticsId",
                cfg->ga_id,
                sizeof(cfg->ga_id));
  json_read_str(root,
                "analytics.microsoftClarityId",
                cfg->clarity_id,
                sizeof(cfg->clarity_id));

  json_read_str(root, "paths.contentDir", cfg->content_dir, sizeof(cfg->content_dir));
  json_read_str(root, "paths.publicDir", cfg->public_dir, sizeof(cfg->public_dir));

  fiobj_free(root);
  return 0;
}
