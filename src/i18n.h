#ifndef FACIL_BLOG_I18N_H
#define FACIL_BLOG_I18N_H

#include <stddef.h>

typedef enum blog_lang_e {
  BLOG_LANG_ZH = 0,
  BLOG_LANG_EN = 1,
} blog_lang_e;

typedef struct i18n_strings_s {
  const char *code;            /* "zh" / "en" */
  const char *html_lang;       /* "zh-CN" / "en-US" */
  const char *other_code;      /* "en" / "zh" */
  const char *switch_label;    /* "EN" / "中文" */
  const char *switch_title;    /* "Switch to English" / "切换到中文" */
  const char *theme_aria;      /* "切换深浅主题" / "Toggle theme" */
  const char *search_aria;     /* "搜索文章 (Ctrl+K)" / "Search posts (Ctrl+K)" */
  const char *back_index;      /* "首页" / "index" */
  const char *toc_aria;        /* "文章目录" / "Table of contents" */
  const char *back_to_top;     /* "回到顶部" / "Back to top" */
  const char *reading_fmt;     /* "%d 分钟阅读" / "%d min read" */
  const char *copy_code;       /* "复制代码" / "Copy code" */
  const char *not_found_title; /* "404 · 页面未找到" / "404 · Not Found" */
  const char *not_found_text;  /* "页面未找到…" / "Page Not Found…" */
  const char *empty_posts;     /* "暂无文章。" / "No posts yet." */
  const char *post_nav_aria;   /* "文章导航" / "Post navigation" */
  const char *prev_post;       /* "上一篇" / "Newer" */
  const char *next_post;       /* "下一篇" / "Older" */
  const char *powered_prefix;  /* "由 " / "Powered by " */
  const char *powered_suffix;  /* " 驱动" / "" */
  const char *bangumi_label;   /* "追番" / "Anime" */
  const char *bangumi_title;   /* "追番记录" / "Anime" */
  const char *bangumi_desc;    /* "我的 Bangumi 追番记录" / "My anime tracking list on Bangumi." */
  const char *music_aria;      /* "音乐播放器" / "Music player" */
  const char *music_no_playing;
  const char *music_lrc_short;
  const char *music_lrc_title;
  const char *music_mute;
  const char *music_mode;
  const char *music_prev;
  const char *music_play;
  const char *music_next;
  const char *music_list;
  const char *music_local;
  const char *music_filter;
  const char *music_empty;
  const char *music_fl_label;
  const char *music_fl_close;
  const char *license_author;  /* "作者" / "Author" */
  const char *license_label;   /* "许可协议" / "License" */
  const char *license_note;    /* "除特别声明外，本站文章采用 " / "Unless otherwise noted, licensed under " */
} i18n_strings_s;

const i18n_strings_s *i18n_get(blog_lang_e lang);
blog_lang_e i18n_parse_lang(const char *s, size_t len, blog_lang_e fallback);

#endif /* FACIL_BLOG_I18N_H */
