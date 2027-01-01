#ifndef FACIL_BLOG_INTERNAL_H
#define FACIL_BLOG_INTERNAL_H

#include "blog.h"
#include "util.h"

#include <stddef.h>
#include <stdint.h>

typedef void (*blog_post_file_cb)(const char *full_path,
                                  const char *filename,
                                  void *udata);

/* blog_post.c */
int blog_parse_post_file(const char *filepath,
                         const char *filename,
                         FIOBJ link_meta,
                         int enable_link_card,
                         int enable_katex,
                         blog_post_s *post);
void blog_free_post(blog_post_s *p);
int blog_compare_posts_desc(const void *a_, const void *b_);
char *blog_load_about_markdown(const char *path);

/* blog_assets.c */
void blog_for_each_post_md(const char *content_dir,
                           blog_post_file_cb cb,
                           void *udata);
uint64_t blog_compute_content_signature(const char *config_path,
                                        const char *content_dir,
                                        const char *public_dir);
void blog_resolve_asset_paths(const char *public_dir, blog_asset_paths_s *out);
void blog_free_music_tracks(blog_music_track_s *tracks, size_t count);
void blog_load_music_playlist(blog_snapshot_s *snap);

#endif /* FACIL_BLOG_INTERNAL_H */
