#ifndef FACIL_BLOG_BLOG_H
#define FACIL_BLOG_BLOG_H

#include "config.h"
#include "fio_runtime.h"
#include "html_enhance.h"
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
  size_t slug_len;
  blog_lang_e lang;
  uint8_t lang_mask; /* bit 0 = ZH exists for slug, bit 1 = EN exists for slug */
  char *title;
  char *description;
  char *pub_date_raw;     /* YYYY-MM-DD */
  char *updated_date_raw; /* optional YYYY-MM-DD */
  char *image;            /* optional og:image (frontmatter or first post img) */
  uint8_t has_cover;      /* 1 when image came explicitly from frontmatter */
  int year;
  int month;
  int day;
  int draft;
  int reading_minutes;
  int has_math;
  unsigned int features;  /* BLOG_FEAT_* bitmask */
  char *html; /* rendered HTML with heading ids */
  blog_toc_item_s *toc;
  size_t toc_count;
} blog_post_s;

/* Pre-rendered HTTP response with pre-compressed Brotli & Gzip variants and ETags. */
typedef struct blog_cached_resp_s {
  char *body;
  size_t body_len;
  char *br_body;
  size_t br_len;
  char *gz_body;
  size_t gz_len;
  char etag_raw[24];
  size_t etag_raw_len;
  char etag_br[28];
  size_t etag_br_len;
  char etag_gz[28];
  size_t etag_gz_len;
} blog_cached_resp_s;

/* O(1) open-addressing hash table entry keyed by post slug. */
typedef struct blog_slug_entry_s {
  const char *slug;           /* borrowed from snapshot->posts[].slug; NULL = empty */
  size_t slug_len;
  uint64_t hash;
  int post_idx[2];            /* index in snapshot->posts[] for ZH (0) / EN (1), or -1 */
  uint8_t lang_mask;          /* bit 0 = has ZH, bit 1 = has EN */
  blog_cached_resp_s page[2]; /* pre-rendered HTML for ZH (0) and EN (1) */
} blog_slug_entry_s;

typedef struct blog_music_track_s {
  char *name;
  char *artist;
  char *url;
  char *cover;
  char *lrc;
} blog_music_track_s;

typedef struct blog_asset_paths_s {
  const char *fonts_css;
  const char *global_css;
  const char *post_css;
  const char *post_extras_css;
  const char *lightbox_css;
  const char *search_css;
  const char *bangumi_css;
  const char *music_css;
  const char *chiri_js;
  const char *post_js;
  const char *lightbox_js;
  const char *embeds_js;
  const char *footnotes_js;
  const char *widgets_js;
  const char *search_js;
  const char *bangumi_js;
  const char *music_js;
  const char *hmr_js;
} blog_asset_paths_s;

/* Immutable, reference-counted snapshot of all loaded blog content and pre-rendered pages. */
typedef struct blog_snapshot_s {
  volatile size_t refcount;
  int dev_mode;
  blog_config_s config;
  blog_asset_paths_s assets;
  char *about_html_zh;
  char *about_html_en;
  blog_post_s *posts;
  size_t post_count;
  blog_slug_entry_s *slug_table;
  size_t slug_table_cap; /* power of 2 */
  uint64_t signature;

  blog_music_track_s *music_tracks;
  size_t music_track_count;

  /* Pre-rendered responses (indexed by blog_lang_e: 0=ZH, 1=EN) */
  blog_cached_resp_s home[2];
  blog_cached_resp_s bangumi[2];
  blog_cached_resp_s music_partial[2];
  blog_cached_resp_s not_found[2];
  blog_cached_resp_s rss[2];
  blog_cached_resp_s atom[2];
  blog_cached_resp_s posts_json[2];
  blog_cached_resp_s robots_txt;
  blog_cached_resp_s sitemap_xml;
} blog_snapshot_s;

typedef struct blog_store_s {
  fio_thread_mutex_t lock;
  char config_path[256];
  int no_reload;
  blog_snapshot_s *current;
  int64_t last_check_ms;
  int reloading;
} blog_store_s;

void blog_store_init(blog_store_s *store, const char *config_path, int no_reload);
void blog_store_destroy(blog_store_s *store);
int blog_store_reload(blog_store_s *store);
int blog_store_maybe_reload(blog_store_s *store);

/* Acquire/release the current immutable snapshot.
 * In no_reload (production) mode, both functions are completely lock-free. */
const blog_snapshot_s *blog_store_acquire(blog_store_s *store);
void blog_store_release(blog_store_s *store, const blog_snapshot_s *snap);

const char *blog_snapshot_about_html(const blog_snapshot_s *snap, blog_lang_e lang);
const blog_slug_entry_s *blog_snapshot_find_slug(const blog_snapshot_s *snap,
                                                 const char *slug,
                                                 size_t slug_len);

#endif /* FACIL_BLOG_BLOG_H */
