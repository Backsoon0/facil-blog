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
  char site_favicon[256];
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
  bool code_fold;
  int code_fold_lines;
  bool cover_image;
  bool image_viewer;
  bool link_card;
  bool katex;

  bool bangumi_enabled;
  char bangumi_user_id[64];
  char bangumi_api_url[256];
  char bangumi_subject_base_url[256];
  char bangumi_nsfw[16];

  bool music_enabled;
  char music_mode[16];
  bool music_local_enabled;
  bool music_meting_enabled;
  char music_playlist_url[256];
  double music_volume;
  char music_play_mode[16];
  bool music_show_lyrics;
  bool music_floating_lyrics;
  char music_meting_api[256];
  char music_meting_server[32];
  char music_meting_type[32];
  char music_meting_id[128];
  char music_meting_auth[128];
  char music_meting_fallbacks[512]; /* newline-separated URLs */

  bool license_enabled;
  char license_name[64];
  char license_url[256];

  bool comment_enabled;
  char comment_provider[32];
  char comment_server_url[256];
  char comment_lang[32];
  char comment_login[16];
  bool comment_pageview;
  char comment_emoji[512]; /* newline-separated URLs */

  char ga_id[64];
  char clarity_id[64];

  char content_dir[256];
  char public_dir[256];
} blog_config_s;

void blog_config_defaults(blog_config_s *cfg);
int blog_config_load(blog_config_s *cfg, const char *json_path);

#endif /* FACIL_BLOG_CONFIG_H */
