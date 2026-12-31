#ifndef FACIL_BLOG_BLOG_H
#define FACIL_BLOG_BLOG_H

#include "config.h"
#include "fio_runtime.h"
#include "i18n.h"

#include <stddef.h>
#include <stdint.h>

typedef struct blog_toc_item_s {
  int level; /* 1..3 */
  char *id;
  char *text;
} blog_toc_item_s;

typedef struct blog_post_s {
  char *slug;
  blog_lang_e lang;
  char *title;
  char *description;
  char *pub_date_raw; /* YYYY-MM-DD */
  int year;
  int month;
  int day;
  int draft;
  int reading_minutes;
  int has_math;
  char *html; /* rendered HTML with heading ids */
  blog_toc_item_s *toc;
  size_t toc_count;
} blog_post_s;

typedef struct blog_store_s {
  fio_lock_i lock;
  char config_path[256];
  blog_config_s config;
  char *about_html_zh;
  char *about_html_en;
  blog_post_s *posts;
  size_t post_count;
  uint64_t signature;
  int64_t last_check_ms;
  int reloading;
} blog_store_s;

void blog_store_init(blog_store_s *store, const char *config_path);
void blog_store_destroy(blog_store_s *store);
int blog_store_reload(blog_store_s *store);
void blog_store_maybe_reload(blog_store_s *store);

/* Caller must hold store->lock while reading the returned pointers. */
const char *blog_store_about_html(const blog_store_s *store, blog_lang_e lang);
const blog_post_s *blog_store_find_post(const blog_store_s *store,
                                        const char *slug,
                                        size_t slug_len,
                                        blog_lang_e lang);
int blog_store_has_lang_variant(const blog_store_s *store,
                                const char *slug,
                                blog_lang_e lang);

#endif /* FACIL_BLOG_BLOG_H */
