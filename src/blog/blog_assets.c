#include "blog_internal.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#else
#include <dirent.h>
#endif

typedef struct blog_asset_desc_s {
  size_t offset;
  const char *src_rel;
  const char *min_rel;
  const char *src_url;
  const char *min_url;
} blog_asset_desc_s;

#define ASSET_ENTRY(field, dir, name, ext)                                     \
  {                                                                            \
      offsetof(blog_asset_paths_s, field),                                     \
      dir "/" name "." ext,                                                    \
      dir "/" name ".min." ext,                                                \
      "/" dir "/" name "." ext,                                                \
      "/" dir "/" name ".min." ext,                                            \
  }

static const blog_asset_desc_s BLOG_ASSETS[] = {
    ASSET_ENTRY(fonts_css, "css", "fonts", "css"),
    ASSET_ENTRY(global_css, "css", "global", "css"),
    ASSET_ENTRY(post_css, "css", "post", "css"),
    ASSET_ENTRY(bangumi_css, "css", "bangumi", "css"),
    ASSET_ENTRY(music_css, "css", "music", "css"),
    ASSET_ENTRY(chiri_js, "js", "chiri", "js"),
    ASSET_ENTRY(post_js, "js", "post", "js"),
    ASSET_ENTRY(lightbox_js, "js", "lightbox", "js"),
    ASSET_ENTRY(embeds_js, "js", "embeds", "js"),
    ASSET_ENTRY(footnotes_js, "js", "footnotes", "js"),
    ASSET_ENTRY(widgets_js, "js", "widgets", "js"),
    ASSET_ENTRY(search_js, "js", "search", "js"),
    ASSET_ENTRY(bangumi_js, "js", "bangumi", "js"),
    ASSET_ENTRY(music_js, "js", "music", "js"),
    ASSET_ENTRY(hmr_js, "js", "hmr", "js"),
};

static uint64_t hash_file_meta(uint64_t h, const char *path) {
  struct stat st;
  if (stat(path, &st) != 0)
    return h ^ 0x9e3779b97f4a7c15ULL;
  h ^= (uint64_t)st.st_mtime * 1099511628211ULL;
  h = (h << 13) | (h >> 51);
  h ^= (uint64_t)st.st_size * 0xbf58476d1ce4e5b9ULL;
  h ^= fio_risky_hash(path, strlen(path), h);
  return h;
}

static void hash_post_cb(const char *full_path, const char *filename, void *udata) {
  (void)filename;
  uint64_t *h = (uint64_t *)udata;
  *h = hash_file_meta(*h, full_path);
}

void blog_for_each_post_md(const char *content_dir,
                           blog_post_file_cb cb,
                           void *udata) {
  if (!content_dir || !cb)
    return;
  char file_path[1024];
#ifdef _WIN32
  char pattern[512];
  int n = snprintf(pattern, sizeof(pattern), "%s/posts/*.md", content_dir);
  if (n <= 0 || (size_t)n >= sizeof(pattern))
    return;
  WIN32_FIND_DATAA ffd;
  HANDLE hf = FindFirstFileA(pattern, &ffd);
  if (hf == INVALID_HANDLE_VALUE)
    return;
  do {
    if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
      continue;
    n = snprintf(file_path,
                 sizeof(file_path),
                 "%s/posts/%s",
                 content_dir,
                 ffd.cFileName);
    if (n > 0 && (size_t)n < sizeof(file_path))
      cb(file_path, ffd.cFileName, udata);
  } while (FindNextFileA(hf, &ffd));
  FindClose(hf);
#else
  char dir_buf[512];
  int n = snprintf(dir_buf, sizeof(dir_buf), "%s/posts", content_dir);
  if (n <= 0 || (size_t)n >= sizeof(dir_buf))
    return;
  DIR *d = opendir(dir_buf);
  if (!d)
    return;
  struct dirent *ent;
  while ((ent = readdir(d)) != NULL) {
    size_t fn_len = strlen(ent->d_name);
    if (fn_len <= 3 || strcmp(ent->d_name + fn_len - 3, ".md") != 0)
      continue;
    n = snprintf(file_path, sizeof(file_path), "%s/%s", dir_buf, ent->d_name);
    if (n > 0 && (size_t)n < sizeof(file_path))
      cb(file_path, ent->d_name, udata);
  }
  closedir(d);
#endif
}

uint64_t blog_compute_content_signature(const char *config_path,
                                        const char *content_dir,
                                        const char *public_dir) {
  uint64_t h = 0xcbf29ce484222325ULL;
  if (config_path && config_path[0])
    h = hash_file_meta(h, config_path);

  static const char *const CONTENT_FILES[] = {
      "about.md",
      "about.en.md",
      "link-cards.json",
  };
  char path_buf[1024];
  for (size_t i = 0; i < sizeof(CONTENT_FILES) / sizeof(CONTENT_FILES[0]); ++i) {
    int n = snprintf(path_buf, sizeof(path_buf), "%s/%s", content_dir, CONTENT_FILES[i]);
    if (n > 0 && (size_t)n < sizeof(path_buf))
      h = hash_file_meta(h, path_buf);
  }

  if (public_dir && public_dir[0]) {
    for (size_t i = 0; i < sizeof(BLOG_ASSETS) / sizeof(BLOG_ASSETS[0]); ++i) {
      int n = snprintf(path_buf, sizeof(path_buf), "%s/%s", public_dir, BLOG_ASSETS[i].src_rel);
      if (n > 0 && (size_t)n < sizeof(path_buf))
        h = hash_file_meta(h, path_buf);
      n = snprintf(path_buf, sizeof(path_buf), "%s/%s", public_dir, BLOG_ASSETS[i].min_rel);
      if (n > 0 && (size_t)n < sizeof(path_buf))
        h = hash_file_meta(h, path_buf);
    }
    static const char *const EXTRA_PUBLIC_FILES[] = {
        "data/playlist.json",
        "vendor/katex/katex.min.css",
        "vendor/katex/katex.min.js",
    };
    for (size_t i = 0; i < sizeof(EXTRA_PUBLIC_FILES) / sizeof(EXTRA_PUBLIC_FILES[0]); ++i) {
      int n = snprintf(path_buf, sizeof(path_buf), "%s/%s", public_dir, EXTRA_PUBLIC_FILES[i]);
      if (n > 0 && (size_t)n < sizeof(path_buf))
        h = hash_file_meta(h, path_buf);
    }
  }

  blog_for_each_post_md(content_dir, hash_post_cb, &h);
  return h;
}

/* Prefer pre-minified asset when present and not older than its readable source. */
static const char *pick_asset_url(const char *public_dir,
                                  const blog_asset_desc_s *desc) {
  if (!public_dir || !public_dir[0])
    return desc->src_url;
  char src_path[1024];
  char min_path[1024];
  int n1 = snprintf(src_path, sizeof(src_path), "%s/%s", public_dir, desc->src_rel);
  int n2 = snprintf(min_path, sizeof(min_path), "%s/%s", public_dir, desc->min_rel);
  if (n1 <= 0 || (size_t)n1 >= sizeof(src_path) || n2 <= 0 ||
      (size_t)n2 >= sizeof(min_path))
    return desc->src_url;

  struct stat min_st;
  if (stat(min_path, &min_st) != 0)
    return desc->src_url;
  struct stat src_st;
  if (stat(src_path, &src_st) == 0 && min_st.st_mtime < src_st.st_mtime)
    return desc->src_url;
  return desc->min_url;
}

void blog_resolve_asset_paths(const char *public_dir, blog_asset_paths_s *out) {
  for (size_t i = 0; i < sizeof(BLOG_ASSETS) / sizeof(BLOG_ASSETS[0]); ++i) {
    const char **slot = (const char **)((char *)out + BLOG_ASSETS[i].offset);
    *slot = pick_asset_url(public_dir, &BLOG_ASSETS[i]);
  }
}

static char *fiobj_dup_hash_str(FIOBJ obj, const char *key, size_t key_len) {
  FIOBJ v = fiobj_hash_get2(obj, key, key_len);
  if (!FIOBJ_TYPE_IS(v, FIOBJ_T_STRING))
    return NULL;
  fio_str_info_s s = fiobj2cstr(v);
  if (!s.buf || !s.len)
    return NULL;
  return blog_xstrdup_n(s.buf, s.len);
}

static int is_safe_media_url(const char *url) {
  return url && blog_is_safe_url(url, strlen(url));
}

void blog_free_music_tracks(blog_music_track_s *tracks, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    free(tracks[i].name);
    free(tracks[i].artist);
    free(tracks[i].url);
    free(tracks[i].cover);
    free(tracks[i].lrc);
  }
  free(tracks);
}

void blog_load_music_playlist(blog_snapshot_s *snap) {
  if (!snap->config.music_enabled || !snap->config.music_local_enabled)
    return;
  const char *rel = snap->config.music_playlist_url;
  if (!rel || rel[0] != '/' || strstr(rel, "..") != NULL)
    return;

  char path[1024];
  int n = snprintf(path, sizeof(path), "%s%s", snap->config.public_dir, rel);
  if (n <= 0 || (size_t)n >= sizeof(path))
    return;

  char *raw = fio_bstr_readfile(NULL, path, 0, 16 * 1024 * 1024);
  if (!raw)
    return;

  size_t consumed = 0;
  FIOBJ root = fiobj_json_parse2(raw, fio_bstr_len(raw), &consumed);
  fio_bstr_free(raw);
  if (!FIOBJ_TYPE_IS(root, FIOBJ_T_ARRAY)) {
    if (!FIOBJ_IS_INVALID(root))
      fiobj_free(root);
    return;
  }

  uint32_t count = fiobj_array_count(root);
  if (count == 0) {
    fiobj_free(root);
    return;
  }

  blog_music_track_s *tracks =
      (blog_music_track_s *)calloc(count, sizeof(*tracks));
  if (!tracks) {
    fiobj_free(root);
    return;
  }

  size_t out_n = 0;
  for (uint32_t i = 0; i < count; ++i) {
    FIOBJ item = fiobj_array_get(root, (int32_t)i);
    if (!FIOBJ_TYPE_IS(item, FIOBJ_T_HASH))
      continue;
    char *url = fiobj_dup_hash_str(item, "url", 3);
    if (!is_safe_media_url(url)) {
      free(url);
      continue;
    }
    char *name = fiobj_dup_hash_str(item, "name", 4);
    if (!name)
      name = fiobj_dup_hash_str(item, "title", 5);
    char *artist = fiobj_dup_hash_str(item, "artist", 6);
    if (!artist)
      artist = fiobj_dup_hash_str(item, "author", 6);
    char *cover = fiobj_dup_hash_str(item, "cover", 5);
    if (!cover)
      cover = fiobj_dup_hash_str(item, "pic", 3);
    if (cover && !is_safe_media_url(cover)) {
      free(cover);
      cover = NULL;
    }
    char *lrc = fiobj_dup_hash_str(item, "lrc", 3);
    if (lrc && (strncmp(lrc, "https://", 8) == 0 ||
                strncmp(lrc, "http://", 7) == 0 || lrc[0] == '/')) {
      if (!is_safe_media_url(lrc)) {
        free(lrc);
        lrc = NULL;
      }
    }

    tracks[out_n].name = name ? name : blog_xstrdup_n("Unknown", 7);
    tracks[out_n].artist = artist ? artist : blog_xstrdup_n("", 0);
    tracks[out_n].url = url;
    tracks[out_n].cover = cover;
    tracks[out_n].lrc = lrc;
    out_n++;
  }

  fiobj_free(root);
  if (out_n == 0) {
    free(tracks);
    return;
  }
  snap->music_tracks = tracks;
  snap->music_track_count = out_n;
}
