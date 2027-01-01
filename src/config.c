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
  cfg->image_viewer = true;
  cfg->link_card = true;
  cfg->katex = true;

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
  json_read_bool(root, "post.imageViewer", &cfg->image_viewer);
  json_read_bool(root, "post.linkCard", &cfg->link_card);
  json_read_bool(root, "post.katex", &cfg->katex);

  json_read_str(root, "paths.contentDir", cfg->content_dir, sizeof(cfg->content_dir));
  json_read_str(root, "paths.publicDir", cfg->public_dir, sizeof(cfg->public_dir));

  fiobj_free(root);
  return 0;
}
