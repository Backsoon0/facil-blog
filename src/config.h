#ifndef FACIL_BLOG_CONFIG_H
#define FACIL_BLOG_CONFIG_H

#include <stdbool.h>

typedef struct blog_config_s {
  char site_title[128];
  char site_title_en[128];
  char site_author[128];
  char site_description[512];
  char site_description_en[512];
  char site_url[256];
  char site_og_image[256];
  char site_language[32];
  char site_icp[128];
  char site_police[128];

  double content_width_rem;
  bool centered_layout;
  bool theme_toggle;
  bool search;
  bool dotted_divider;
  bool show_footer;
  bool fade_animation;

  char date_format[32];
  char date_separator[8];
  bool date_on_right;

  bool reading_time;
  bool toc;
  bool copy_code;
  bool image_viewer;
  bool link_card;
  bool katex;

  char content_dir[256];
  char public_dir[256];
} blog_config_s;

void blog_config_defaults(blog_config_s *cfg);
int blog_config_load(blog_config_s *cfg, const char *json_path);

#endif /* FACIL_BLOG_CONFIG_H */
