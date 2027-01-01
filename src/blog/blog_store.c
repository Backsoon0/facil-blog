#include "blog_internal.h"
#include "render.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void blog_cached_resp_free(blog_cached_resp_s *r) {
  if (!r)
    return;
  free(r->body);
  free(r->br_body);
  free(r->gz_body);
  memset(r, 0, sizeof(*r));
}

static void blog_cached_resp_build(blog_cached_resp_s *dst, char *bstr) {
  memset(dst, 0, sizeof(*dst));
  if (!bstr)
    return;
  size_t len = fio_bstr_len(bstr);
  dst->body = blog_xstrdup_n(bstr, len);
  fio_bstr_free(bstr);
  if (!dst->body)
    return;
  dst->body_len = len;

  uint64_t hash = fio_risky_hash(dst->body, len, 0x517cc1b727220a95ULL);
  int n = snprintf(dst->etag_raw,
                   sizeof(dst->etag_raw),
                   "\"%016llx\"",
                   (unsigned long long)hash);
  dst->etag_raw_len = (n > 0 && (size_t)n < sizeof(dst->etag_raw)) ? (size_t)n : 0;
  n = snprintf(dst->etag_br,
               sizeof(dst->etag_br),
               "\"%016llx-br\"",
               (unsigned long long)hash);
  dst->etag_br_len = (n > 0 && (size_t)n < sizeof(dst->etag_br)) ? (size_t)n : 0;
  n = snprintf(dst->etag_gz,
               sizeof(dst->etag_gz),
               "\"%016llx-gz\"",
               (unsigned long long)hash);
  dst->etag_gz_len = (n > 0 && (size_t)n < sizeof(dst->etag_gz)) ? (size_t)n : 0;

  if (len >= 256) {
    /* Pre-compress Brotli (quality 5: fast startup, compact output) */
    size_t br_bound = fio_brotli_compress_bound(len);
    char *br_buf = (char *)malloc(br_bound);
    if (br_buf) {
      size_t br_len = fio_brotli_compress(br_buf, br_bound, dst->body, len, 5);
      if (br_len > 0 && br_len < len) {
        char *shrunk = (char *)realloc(br_buf, br_len);
        dst->br_body = shrunk ? shrunk : br_buf;
        dst->br_len = br_len;
      } else {
        free(br_buf);
      }
    }
    /* Pre-compress Gzip (level 6) */
    size_t gz_bound = fio_deflate_compress_bound(len) + 18;
    char *gz_buf = (char *)malloc(gz_bound);
    if (gz_buf) {
      size_t gz_len = fio_gzip_compress(gz_buf, gz_bound, dst->body, len, 6);
      if (gz_len > 0 && gz_len < len) {
        char *shrunk = (char *)realloc(gz_buf, gz_len);
        dst->gz_body = shrunk ? shrunk : gz_buf;
        dst->gz_len = gz_len;
      } else {
        free(gz_buf);
      }
    }
  }
}

static uint64_t slug_hash(const char *slug, size_t len) {
  return fio_risky_hash(slug, len, 0x9e3779b97f4a7c15ULL);
}

static void build_slug_table(blog_snapshot_s *snap) {
  if (!snap->post_count)
    return;
  size_t cap = 16;
  while (cap < snap->post_count * 2)
    cap <<= 1;

  blog_slug_entry_s *tbl = (blog_slug_entry_s *)calloc(cap, sizeof(*tbl));
  if (!tbl)
    return;
  size_t mask = cap - 1;

  for (size_t i = 0; i < snap->post_count; ++i) {
    blog_post_s *p = &snap->posts[i];
    uint64_t h = slug_hash(p->slug, p->slug_len);
    size_t idx = (size_t)(h & mask);
    while (tbl[idx].slug != NULL) {
      if (tbl[idx].hash == h && tbl[idx].slug_len == p->slug_len &&
          memcmp(tbl[idx].slug, p->slug, p->slug_len) == 0) {
        break;
      }
      idx = (idx + 1) & mask;
    }
    if (tbl[idx].slug == NULL) {
      tbl[idx].slug = p->slug;
      tbl[idx].slug_len = p->slug_len;
      tbl[idx].hash = h;
      tbl[idx].post_idx[0] = -1;
      tbl[idx].post_idx[1] = -1;
      tbl[idx].lang_mask = 0;
    }
    int lang_i = (p->lang == BLOG_LANG_EN) ? 1 : 0;
    if (tbl[idx].post_idx[lang_i] < 0)
      tbl[idx].post_idx[lang_i] = (int)i;
    tbl[idx].lang_mask |= (uint8_t)(1u << lang_i);
  }

  snap->slug_table = tbl;
  snap->slug_table_cap = cap;

  /* Propagate precomputed lang_mask onto every post for O(1) listing visibility */
  for (size_t i = 0; i < snap->post_count; ++i) {
    blog_post_s *p = &snap->posts[i];
    const blog_slug_entry_s *ent = blog_snapshot_find_slug(snap, p->slug, p->slug_len);
    p->lang_mask = ent ? ent->lang_mask : (uint8_t)(1u << ((p->lang == BLOG_LANG_EN) ? 1 : 0));
  }
}

static void prerender_snapshot(blog_snapshot_s *snap) {
  for (int l = 0; l < 2; ++l) {
    blog_lang_e lang = (l == 1) ? BLOG_LANG_EN : BLOG_LANG_ZH;
    blog_cached_resp_build(&snap->home[l], render_home_page(snap, lang));
    if (snap->config.bangumi_enabled)
      blog_cached_resp_build(&snap->bangumi[l], render_bangumi_page(snap, lang));
    if (snap->config.music_enabled) {
      blog_cached_resp_build(&snap->music_partial[l],
                             render_music_partial(snap, lang));
    }
    blog_cached_resp_build(&snap->not_found[l], render_404_page(snap, lang));
    blog_cached_resp_build(&snap->rss[l], render_rss_feed(snap, lang));
    blog_cached_resp_build(&snap->atom[l], render_atom_feed(snap, lang));
    blog_cached_resp_build(&snap->posts_json[l], render_posts_json(snap, lang));
  }
  blog_cached_resp_build(&snap->robots_txt, render_robots_txt(snap));
  blog_cached_resp_build(&snap->sitemap_xml, render_sitemap_xml(snap));

  for (size_t i = 0; i < snap->slug_table_cap; ++i) {
    blog_slug_entry_s *ent = &snap->slug_table[i];
    if (!ent->slug)
      continue;
    for (int l = 0; l < 2; ++l) {
      blog_lang_e lang = (l == 1) ? BLOG_LANG_EN : BLOG_LANG_ZH;
      int idx = ent->post_idx[l];
      if (idx < 0)
        idx = ent->post_idx[1 - l];
      if (idx >= 0) {
        blog_cached_resp_build(&ent->page[l],
                               render_post_page(snap, &snap->posts[idx], lang));
      }
    }
  }
}

static void blog_snapshot_free(blog_snapshot_s *snap) {
  if (!snap)
    return;
  for (int l = 0; l < 2; ++l) {
    blog_cached_resp_free(&snap->home[l]);
    blog_cached_resp_free(&snap->bangumi[l]);
    blog_cached_resp_free(&snap->music_partial[l]);
    blog_cached_resp_free(&snap->not_found[l]);
    blog_cached_resp_free(&snap->rss[l]);
    blog_cached_resp_free(&snap->atom[l]);
    blog_cached_resp_free(&snap->posts_json[l]);
  }
  blog_cached_resp_free(&snap->robots_txt);
  blog_cached_resp_free(&snap->sitemap_xml);

  for (size_t i = 0; i < snap->slug_table_cap; ++i) {
    if (snap->slug_table[i].slug) {
      blog_cached_resp_free(&snap->slug_table[i].page[0]);
      blog_cached_resp_free(&snap->slug_table[i].page[1]);
    }
  }
  free(snap->slug_table);

  free(snap->about_html_zh);
  free(snap->about_html_en);
  for (size_t i = 0; i < snap->post_count; ++i)
    blog_free_post(&snap->posts[i]);
  free(snap->posts);
  blog_free_music_tracks(snap->music_tracks, snap->music_track_count);
  free(snap);
}

void blog_store_init(blog_store_s *store, const char *config_path, int no_reload) {
  memset(store, 0, sizeof(*store));
  fio_thread_mutex_init(&store->lock);
  store->no_reload = no_reload ? 1 : 0;
  if (config_path) {
    snprintf(store->config_path, sizeof(store->config_path), "%s", config_path);
  }
}

void blog_store_destroy(blog_store_s *store) {
  fio_thread_mutex_lock(&store->lock);
  blog_snapshot_s *old = store->current;
  store->current = NULL;
  fio_thread_mutex_unlock(&store->lock);
  fio_thread_mutex_destroy(&store->lock);
  if (old && fio_atomic_sub_fetch(&old->refcount, 1) == 0)
    blog_snapshot_free(old);
}

typedef struct post_load_ctx_s {
  const blog_snapshot_s *snap;
  FIOBJ link_meta;
  blog_post_s *posts;
  size_t count;
  size_t cap;
} post_load_ctx_s;

static void load_post_cb(const char *file_path, const char *filename, void *udata) {
  if (filename[0] == '_')
    return; /* Chiri convention: _draft files ignored */
  post_load_ctx_s *ctx = (post_load_ctx_s *)udata;
  blog_post_s post;
  if (blog_parse_post_file(file_path,
                           filename,
                           ctx->link_meta,
                           ctx->snap->config.link_card ? 1 : 0,
                           ctx->snap->config.katex ? 1 : 0,
                           &post) != 0)
    return;
  if (ctx->count == ctx->cap) {
    size_t new_cap = ctx->cap ? ctx->cap * 2 : 16;
    blog_post_s *np = (blog_post_s *)realloc(ctx->posts, new_cap * sizeof(*ctx->posts));
    if (!np) {
      blog_free_post(&post);
      return;
    }
    ctx->posts = np;
    ctx->cap = new_cap;
  }
  ctx->posts[ctx->count++] = post;
}

int blog_store_reload(blog_store_s *store) {
  blog_snapshot_s *snap = (blog_snapshot_s *)calloc(1, sizeof(*snap));
  if (!snap)
    return -1;
  snap->refcount = 1; /* owned by store->current */
  snap->dev_mode = store->no_reload ? 0 : 1;

  blog_config_load(&snap->config, store->config_path);
  blog_resolve_asset_paths(snap->config.public_dir, &snap->assets);

  /* Load content/about.md (zh/default) and content/about.en.md (en) */
  char about_path[1024];
  int n = snprintf(about_path, sizeof(about_path), "%s/about.md", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(about_path))
    snap->about_html_zh = blog_load_about_markdown(about_path);
  n = snprintf(about_path, sizeof(about_path), "%s/about.en.md", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(about_path))
    snap->about_html_en = blog_load_about_markdown(about_path);

  /* Load optional content/link-cards.json for ::link{url="..."} metadata */
  FIOBJ link_meta = FIOBJ_INVALID;
  char meta_path[1024];
  n = snprintf(meta_path, sizeof(meta_path), "%s/link-cards.json", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(meta_path)) {
    char *meta_raw = fio_bstr_readfile(NULL, meta_path, 0, 4 * 1024 * 1024);
    if (meta_raw) {
      size_t consumed = 0;
      link_meta = fiobj_json_parse2(meta_raw, fio_bstr_len(meta_raw), &consumed);
      fio_bstr_free(meta_raw);
    }
  }

  /* Scan markdown files in content/posts */
  post_load_ctx_s ctx = {
      .snap = snap,
      .link_meta = link_meta,
  };
  blog_for_each_post_md(snap->config.content_dir, load_post_cb, &ctx);

  if (!FIOBJ_IS_INVALID(link_meta))
    fiobj_free(link_meta);

  blog_post_s *posts = ctx.posts;
  size_t post_count = ctx.count;

  if (post_count > 1)
    qsort(posts, post_count, sizeof(*posts), blog_compare_posts_desc);

  snap->posts = posts;
  snap->post_count = post_count;
  snap->signature = blog_compute_content_signature(store->config_path,
                                              snap->config.content_dir,
                                              snap->config.public_dir);

  build_slug_table(snap);
  blog_load_music_playlist(snap);
  prerender_snapshot(snap);

  fio_thread_mutex_lock(&store->lock);
  blog_snapshot_s *old = store->current;
  store->current = snap;
  store->last_check_ms = fio_time_milli();
  fio_thread_mutex_unlock(&store->lock);

  if (old && fio_atomic_sub_fetch(&old->refcount, 1) == 0)
    blog_snapshot_free(old);

  FIO_LOG_INFO("Loaded & pre-rendered %zu post(s) from '%s/posts' (site: %s)",
               post_count,
               snap->config.content_dir,
               snap->config.site_title);
  return 0;
}

int blog_store_maybe_reload(blog_store_s *store) {
  if (store->no_reload)
    return 0;

  int64_t now = fio_time_milli();
  fio_thread_mutex_lock(&store->lock);
  int should_check =
      (!store->reloading && store->current && (now - store->last_check_ms >= 1000));
  uint64_t cur_sig = 0;
  char content_dir[256] = {0};
  char public_dir[256] = {0};
  if (should_check) {
    cur_sig = store->current->signature;
    memcpy(content_dir, store->current->config.content_dir, sizeof(content_dir));
    memcpy(public_dir, store->current->config.public_dir, sizeof(public_dir));
    store->last_check_ms = now;
    store->reloading = 1;
  }
  fio_thread_mutex_unlock(&store->lock);

  if (!should_check)
    return 0;

  int reloaded = 0;
  uint64_t new_sig = blog_compute_content_signature(store->config_path,
                                               content_dir,
                                               public_dir);
  if (new_sig != cur_sig) {
    FIO_LOG_INFO("Content or config change detected; hot-reloading blog...");
    if (blog_store_reload(store) == 0)
      reloaded = 1;
  }

  fio_thread_mutex_lock(&store->lock);
  store->reloading = 0;
  fio_thread_mutex_unlock(&store->lock);
  return reloaded;
}

const blog_snapshot_s *blog_store_acquire(blog_store_s *store) {
  if (store->no_reload)
    return store->current;
  fio_thread_mutex_lock(&store->lock);
  blog_snapshot_s *snap = store->current;
  if (snap)
    fio_atomic_add(&snap->refcount, 1);
  fio_thread_mutex_unlock(&store->lock);
  return snap;
}

void blog_store_release(blog_store_s *store, const blog_snapshot_s *snap) {
  if (!snap || store->no_reload)
    return;
  if (fio_atomic_sub_fetch(&((blog_snapshot_s *)snap)->refcount, 1) == 0)
    blog_snapshot_free((blog_snapshot_s *)snap);
}

const char *blog_snapshot_about_html(const blog_snapshot_s *snap, blog_lang_e lang) {
  if (!snap)
    return NULL;
  if (lang == BLOG_LANG_EN && snap->about_html_en && snap->about_html_en[0])
    return snap->about_html_en;
  if (snap->about_html_zh && snap->about_html_zh[0])
    return snap->about_html_zh;
  return snap->about_html_en;
}

const blog_slug_entry_s *blog_snapshot_find_slug(const blog_snapshot_s *snap,
                                                 const char *slug,
                                                 size_t slug_len) {
  if (!snap || !snap->slug_table || !snap->slug_table_cap || !slug || !slug_len)
    return NULL;
  uint64_t h = slug_hash(slug, slug_len);
  size_t mask = snap->slug_table_cap - 1;
  size_t idx = (size_t)(h & mask);
  while (snap->slug_table[idx].slug != NULL) {
    const blog_slug_entry_s *e = &snap->slug_table[idx];
    if (e->hash == h && e->slug_len == slug_len &&
        memcmp(e->slug, slug, slug_len) == 0) {
      return e;
    }
    idx = (idx + 1) & mask;
  }
  return NULL;
}
