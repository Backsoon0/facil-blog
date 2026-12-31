#include "blog.h"
#include "embed.h"
#include "../third_party/md4c/md4c-html.h"

#include <ctype.h>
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

/* *****************************************************************************
Helpers
***************************************************************************** */

static char *xstrdup_n(const char *s, size_t n) {
  char *p = (char *)malloc(n + 1);
  if (!p)
    return NULL;
  if (n > 0 && s)
    memcpy(p, s, n);
  p[n] = '\0';
  return p;
}

static char *xstrdup(const char *s) {
  if (!s)
    return xstrdup_n("", 0);
  return xstrdup_n(s, strlen(s));
}

static char *read_entire_file(const char *path, size_t *out_len) {
  FILE *fp = fopen(path, "rb");
  if (!fp)
    return NULL;
  fseek(fp, 0, SEEK_END);
  long sz = ftell(fp);
  fseek(fp, 0, SEEK_SET);
  if (sz < 0 || sz > 16 * 1024 * 1024) {
    fclose(fp);
    return NULL;
  }
  char *buf = (char *)malloc((size_t)sz + 1);
  if (!buf) {
    fclose(fp);
    return NULL;
  }
  size_t n = fread(buf, 1, (size_t)sz, fp);
  fclose(fp);
  buf[n] = '\0';
  if (out_len)
    *out_len = n;
  return buf;
}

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

/* Strip UTF-8 BOM if present */
static const char *skip_bom(const char *s, size_t *len) {
  if (*len >= 3 && (unsigned char)s[0] == 0xEF && (unsigned char)s[1] == 0xBB &&
      (unsigned char)s[2] == 0xBF) {
    *len -= 3;
    return s + 3;
  }
  return s;
}

static void trim_span(const char **p, size_t *len) {
  while (*len > 0 && (**p == ' ' || **p == '\t' || **p == '\r' || **p == '\n')) {
    (*p)++;
    (*len)--;
  }
  while (*len > 0 && ((*p)[*len - 1] == ' ' || (*p)[*len - 1] == '\t' ||
                      (*p)[*len - 1] == '\r' || (*p)[*len - 1] == '\n')) {
    (*len)--;
  }
}

static void unquote_span(const char **p, size_t *len) {
  trim_span(p, len);
  if (*len >= 2 &&
      (((*p)[0] == '"' && (*p)[*len - 1] == '"') ||
       ((*p)[0] == '\'' && (*p)[*len - 1] == '\''))) {
    (*p)++;
    *len -= 2;
  }
}

/* *****************************************************************************
Markdown -> HTML via md4c + Heading ID injection + TOC extraction
***************************************************************************** */

typedef struct md_buf_s {
  char *bstr;
} md_buf_s;

static void md4c_output_cb(const MD_CHAR *text, MD_SIZE size, void *udata) {
  md_buf_s *out = (md_buf_s *)udata;
  out->bstr = fio_bstr_write(out->bstr, text, (size_t)size);
}

static char *render_markdown_raw(const char *md, size_t md_len, int enable_katex) {
  md_buf_s out = {0};
  /* Enable full GFM + optional LaTeX math spans ($...$ and $$...$$) */
  unsigned parser_flags = MD_DIALECT_GITHUB | (enable_katex ? MD_FLAG_LATEXMATHSPANS : 0);
  unsigned renderer_flags = MD_HTML_FLAG_SKIP_UTF8_BOM;
  md_html(md, (MD_SIZE)md_len, md4c_output_cb, &out, parser_flags, renderer_flags);
  if (!out.bstr)
    out.bstr = fio_bstr_write(NULL, "", 0);
  return out.bstr;
}

/* Strip HTML tags and decode basic entities to get clean TOC label */
static char *strip_html_text(const char *html, size_t len) {
  char *out = (char *)malloc(len + 1);
  if (!out)
    return xstrdup("");
  size_t w = 0;
  int in_tag = 0;
  for (size_t i = 0; i < len; ++i) {
    if (html[i] == '<') {
      in_tag = 1;
      continue;
    }
    if (html[i] == '>') {
      in_tag = 0;
      continue;
    }
    if (in_tag)
      continue;
    if (html[i] == '&') {
      if (i + 4 <= len && memcmp(html + i, "&lt;", 4) == 0) {
        out[w++] = '<';
        i += 3;
        continue;
      }
      if (i + 4 <= len && memcmp(html + i, "&gt;", 4) == 0) {
        out[w++] = '>';
        i += 3;
        continue;
      }
      if (i + 5 <= len && memcmp(html + i, "&amp;", 5) == 0) {
        out[w++] = '&';
        i += 4;
        continue;
      }
      if (i + 6 <= len && memcmp(html + i, "&quot;", 6) == 0) {
        out[w++] = '"';
        i += 5;
        continue;
      }
    }
    out[w++] = html[i];
  }
  out[w] = '\0';
  return out;
}

/* Generate URL-safe heading ID supporting both Latin and UTF-8 (CJK) headings */
static char *slugify_heading(const char *text, size_t fallback_index) {
  size_t len = strlen(text);
  char *id = (char *)malloc(len * 2 + 32);
  if (!id)
    return xstrdup("section");
  size_t w = 0;
  int last_dash = 1;
  for (size_t i = 0; i < len; ++i) {
    unsigned char c = (unsigned char)text[i];
    if (c >= 0x80) {
      /* Keep UTF-8 multibyte chars directly (valid in HTML5 id attributes) */
      id[w++] = (char)c;
      last_dash = 0;
    } else if (isalnum(c)) {
      id[w++] = (char)tolower(c);
      last_dash = 0;
    } else if (c == ' ' || c == '-' || c == '_' || c == '/' || c == '.') {
      if (!last_dash) {
        id[w++] = '-';
        last_dash = 1;
      }
    }
  }
  while (w > 0 && id[w - 1] == '-')
    w--;
  if (w == 0)
    snprintf(id, 32, "section-%zu", fallback_index);
  else
    id[w] = '\0';
  return id;
}

/* Post-process rendered HTML to inject id="..." on <h1>, <h2>, <h3> and collect TOC */
static char *inject_heading_ids_and_toc(const char *raw_html,
                                        size_t raw_len,
                                        blog_toc_item_s **out_toc,
                                        size_t *out_toc_count) {
  char *result = NULL;
  blog_toc_item_s *toc = NULL;
  size_t toc_count = 0;
  size_t toc_cap = 0;

  size_t i = 0;
  while (i < raw_len) {
    if (i + 4 <= raw_len && raw_html[i] == '<' && raw_html[i + 1] == 'h' &&
        (raw_html[i + 2] == '1' || raw_html[i + 2] == '2' ||
         raw_html[i + 2] == '3') &&
        raw_html[i + 3] == '>') {
      int level = raw_html[i + 2] - '0';
      char close_tag[6] = {'<', '/', 'h', raw_html[i + 2], '>', '\0'};
      const char *content_start = raw_html + i + 4;
      const char *close_pos = strstr(content_start, close_tag);
      if (close_pos && close_pos < raw_html + raw_len) {
        size_t content_len = (size_t)(close_pos - content_start);
        char *plain = strip_html_text(content_start, content_len);
        char *base_id = slugify_heading(plain, toc_count + 1);
        if (!plain || !base_id) {
          free(plain);
          free(base_id);
          result = fio_bstr_write(result, raw_html + i, 1);
          i++;
          continue;
        }

        /* Ensure unique id */
        char *final_id = base_id;
        int dup_num = 1;
        for (;;) {
          int collision = 0;
          for (size_t k = 0; k < toc_count; ++k) {
            if (strcmp(toc[k].id, final_id) == 0) {
              collision = 1;
              break;
            }
          }
          if (!collision)
            break;
          dup_num++;
          size_t ncap = strlen(base_id) + 16;
          char *cand = (char *)malloc(ncap);
          if (!cand)
            break;
          snprintf(cand, ncap, "%s-%d", base_id, dup_num);
          if (final_id != base_id)
            free(final_id);
          final_id = cand;
        }
        if (final_id != base_id)
          free(base_id);

        /* Append TOC item (OOM-safe realloc) */
        if (toc_count == toc_cap) {
          size_t new_cap = toc_cap ? toc_cap * 2 : 8;
          blog_toc_item_s *nt = (blog_toc_item_s *)realloc(toc, new_cap * sizeof(*toc));
          if (!nt) {
            free(final_id);
            free(plain);
            result = fio_bstr_write(result, raw_html + i, 1);
            i++;
            continue;
          }
          toc = nt;
          toc_cap = new_cap;
        }
        toc[toc_count].level = level;
        toc[toc_count].id = final_id;
        toc[toc_count].text = plain;
        toc_count++;

        /* Emit <hN id="...">inner</hN> */
        char open_buf[16];
        snprintf(open_buf, sizeof(open_buf), "<h%d id=\"", level);
        result = fio_bstr_write2(
            result,
            FIO_STRING_WRITE_STR1(open_buf),
            FIO_STRING_WRITE_STR1(final_id),
            FIO_STRING_WRITE_STR2("\">", 2),
            FIO_STRING_WRITE_STR2(content_start, content_len),
            FIO_STRING_WRITE_STR2(close_tag, 5));

        i = (size_t)((close_pos + 5) - raw_html);
        continue;
      }
    }
    result = fio_bstr_write(result, raw_html + i, 1);
    i++;
  }

  *out_toc = toc;
  *out_toc_count = toc_count;
  if (!result)
    result = fio_bstr_write(NULL, "", 0);
  char *copy = xstrdup_n(result, fio_bstr_len(result));
  fio_bstr_free(result);
  return copy;
}

/* Estimate reading time for mixed CJK + Latin Markdown */
static int estimate_reading_minutes(const char *body, size_t len) {
  size_t cjk_chars = 0;
  size_t latin_words = 0;
  int in_word = 0;

  for (size_t i = 0; i < len; ++i) {
    unsigned char c = (unsigned char)body[i];
    if (c >= 0xE0) {
      /* 3-byte UTF-8 sequence (mostly CJK) */
      cjk_chars++;
      if (i + 2 < len)
        i += 2;
      in_word = 0;
    } else if (isalnum(c)) {
      if (!in_word) {
        latin_words++;
        in_word = 1;
      }
    } else {
      in_word = 0;
    }
  }

  double minutes = (double)cjk_chars / 350.0 + (double)latin_words / 220.0;
  int rounded = (int)(minutes + 0.5);
  return rounded < 1 ? 1 : rounded;
}

/* *****************************************************************************
Frontmatter & Post Loading
***************************************************************************** */

static void parse_date_parts(const char *raw, int *y, int *m, int *d) {
  *y = 1970;
  *m = 1;
  *d = 1;
  if (!raw)
    return;
  int py = 0, pm = 0, pd = 0;
  if (sscanf(raw, "%d-%d-%d", &py, &pm, &pd) == 3 ||
      sscanf(raw, "%d.%d.%d", &py, &pm, &pd) == 3 ||
      sscanf(raw, "%d/%d/%d", &py, &pm, &pd) == 3) {
    if (py >= 1900 && py <= 9999 && pm >= 1 && pm <= 12 && pd >= 1 && pd <= 31) {
      *y = py;
      *m = pm;
      *d = pd;
    }
  }
}

static int parse_post_file(const char *filepath,
                           const char *filename,
                           FIOBJ link_meta,
                           int enable_link_card,
                           int enable_katex,
                           blog_post_s *post) {
  memset(post, 0, sizeof(*post));
  size_t raw_len = 0;
  char *raw = read_entire_file(filepath, &raw_len);
  if (!raw)
    return -1;

  const char *p = skip_bom(raw, &raw_len);
  const char *end = p + raw_len;
  const char *body = p;

  /* Slug & language from filename:
   * - foo.en.md -> slug "foo", lang EN
   * - foo.zh.md -> slug "foo", lang ZH
   * - foo.md    -> slug "foo", lang ZH (overridable via frontmatter lang:) */
  size_t fn_len = strlen(filename);
  size_t slug_len = (fn_len > 3 && strcmp(filename + fn_len - 3, ".md") == 0)
                        ? fn_len - 3
                        : fn_len;
  post->lang = BLOG_LANG_ZH;
  if (slug_len > 3 && memcmp(filename + slug_len - 3, ".en", 3) == 0) {
    post->lang = BLOG_LANG_EN;
    slug_len -= 3;
  } else if (slug_len > 3 && memcmp(filename + slug_len - 3, ".zh", 3) == 0) {
    post->lang = BLOG_LANG_ZH;
    slug_len -= 3;
  }
  post->slug = xstrdup_n(filename, slug_len);
  if (!post->slug) {
    free(raw);
    return -1;
  }

  /* Check for YAML-style frontmatter starting with --- */
  if (end - p >= 4 && memcmp(p, "---", 3) == 0 &&
      (p[3] == '\n' || (p[3] == '\r' && end - p >= 5 && p[4] == '\n'))) {
    const char *line = (p[3] == '\r') ? p + 5 : p + 4;
    while (line < end) {
      const char *nl = (const char *)memchr(line, '\n', (size_t)(end - line));
      size_t line_len = nl ? (size_t)(nl - line) : (size_t)(end - line);
      const char *t = line;
      size_t tlen = line_len;
      trim_span(&t, &tlen);

      if (tlen == 3 && memcmp(t, "---", 3) == 0) {
        body = nl ? (nl + 1) : end;
        break;
      }

      const char *colon = (const char *)memchr(t, ':', tlen);
      if (colon) {
        const char *k = t;
        size_t klen = (size_t)(colon - t);
        trim_span(&k, &klen);

        const char *v = colon + 1;
        size_t vlen = (size_t)((t + tlen) - v);
        unquote_span(&v, &vlen);

        if (klen == 5 && strncmp(k, "title", 5) == 0) {
          free(post->title);
          post->title = xstrdup_n(v, vlen);
        } else if ((klen == 7 && strncmp(k, "pubDate", 7) == 0) ||
                   (klen == 4 && strncmp(k, "date", 4) == 0)) {
          free(post->pub_date_raw);
          post->pub_date_raw = xstrdup_n(v, vlen);
        } else if (klen == 11 && strncmp(k, "description", 11) == 0) {
          free(post->description);
          post->description = xstrdup_n(v, vlen);
        } else if (klen == 5 && strncmp(k, "draft", 5) == 0) {
          post->draft = (vlen == 4 && strncmp(v, "true", 4) == 0) ? 1 : 0;
        } else if (klen == 4 && strncmp(k, "lang", 4) == 0) {
          post->lang = i18n_parse_lang(v, vlen, post->lang);
        }
      }

      if (!nl)
        break;
      line = nl + 1;
    }
  }

  if (post->draft) {
    free(raw);
    free(post->slug);
    free(post->title);
    free(post->description);
    free(post->pub_date_raw);
    memset(post, 0, sizeof(*post));
    return 1; /* skipped draft */
  }

  if (!post->title || !post->title[0]) {
    free(post->title);
    post->title = xstrdup(post->slug);
  }
  if (!post->pub_date_raw || !post->pub_date_raw[0]) {
    free(post->pub_date_raw);
    post->pub_date_raw = xstrdup("2026-01-01");
  }
  if (!post->description) {
    post->description = xstrdup("");
  }
  if (!post->title || !post->pub_date_raw || !post->description) {
    free(raw);
    free(post->slug);
    free(post->title);
    free(post->description);
    free(post->pub_date_raw);
    memset(post, 0, sizeof(*post));
    return -1;
  }

  parse_date_parts(post->pub_date_raw, &post->year, &post->month, &post->day);

  size_t body_len = (size_t)(end - body);
  post->reading_minutes = estimate_reading_minutes(body, body_len);

  char *preprocessed = embed_preprocess_markdown(body, body_len, link_meta, enable_link_card);
  char *raw_html = render_markdown_raw(preprocessed, fio_bstr_len(preprocessed), enable_katex);
  fio_bstr_free(preprocessed);
  post->html = inject_heading_ids_and_toc(raw_html,
                                          fio_bstr_len(raw_html),
                                          &post->toc,
                                          &post->toc_count);
  post->has_math = (enable_katex && post->html && strstr(post->html, "<x-equation") != NULL) ? 1 : 0;
  fio_bstr_free(raw_html);
  free(raw);
  return 0;
}

static void free_post(blog_post_s *p) {
  if (!p)
    return;
  free(p->slug);
  free(p->title);
  free(p->description);
  free(p->pub_date_raw);
  free(p->html);
  for (size_t i = 0; i < p->toc_count; ++i) {
    free(p->toc[i].id);
    free(p->toc[i].text);
  }
  free(p->toc);
  memset(p, 0, sizeof(*p));
}

static int compare_posts_desc(const void *a_, const void *b_) {
  const blog_post_s *a = (const blog_post_s *)a_;
  const blog_post_s *b = (const blog_post_s *)b_;
  if (a->year != b->year)
    return b->year - a->year;
  if (a->month != b->month)
    return b->month - a->month;
  if (a->day != b->day)
    return b->day - a->day;
  return strcmp(a->slug, b->slug);
}

static uint64_t compute_content_signature(const char *config_path,
                                          const char *content_dir,
                                          const char *public_dir) {
  uint64_t h = 0xcbf29ce484222325ULL;
  if (config_path && config_path[0])
    h = hash_file_meta(h, config_path);

  char path_buf[512];
  snprintf(path_buf, sizeof(path_buf), "%s/about.md", content_dir);
  h = hash_file_meta(h, path_buf);
  snprintf(path_buf, sizeof(path_buf), "%s/about.en.md", content_dir);
  h = hash_file_meta(h, path_buf);
  snprintf(path_buf, sizeof(path_buf), "%s/link-cards.json", content_dir);
  h = hash_file_meta(h, path_buf);

  if (public_dir && public_dir[0]) {
    snprintf(path_buf, sizeof(path_buf), "%s/css/global.css", public_dir);
    h = hash_file_meta(h, path_buf);
    snprintf(path_buf, sizeof(path_buf), "%s/css/post.css", public_dir);
    h = hash_file_meta(h, path_buf);
    snprintf(path_buf, sizeof(path_buf), "%s/js/chiri.js", public_dir);
    h = hash_file_meta(h, path_buf);
  }

#ifdef _WIN32
  char pattern[512];
  snprintf(pattern, sizeof(pattern), "%s/posts/*.md", content_dir);
  WIN32_FIND_DATAA ffd;
  HANDLE hf = FindFirstFileA(pattern, &ffd);
  if (hf != INVALID_HANDLE_VALUE) {
    do {
      if (!(ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
        snprintf(path_buf,
                 sizeof(path_buf),
                 "%s/posts/%s",
                 content_dir,
                 ffd.cFileName);
        h = hash_file_meta(h, path_buf);
      }
    } while (FindNextFileA(hf, &ffd));
    FindClose(hf);
  }
#else
  char dir_buf[512];
  snprintf(dir_buf, sizeof(dir_buf), "%s/posts", content_dir);
  DIR *d = opendir(dir_buf);
  if (d) {
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
      size_t n = strlen(ent->d_name);
      if (n > 3 && strcmp(ent->d_name + n - 3, ".md") == 0) {
        snprintf(path_buf, sizeof(path_buf), "%s/%s", dir_buf, ent->d_name);
        h = hash_file_meta(h, path_buf);
      }
    }
    closedir(d);
  }
#endif
  return h;
}

/* *****************************************************************************
Public Store API
***************************************************************************** */

void blog_store_init(blog_store_s *store, const char *config_path) {
  memset(store, 0, sizeof(*store));
  store->lock = FIO_LOCK_INIT;
  if (config_path) {
    snprintf(store->config_path, sizeof(store->config_path), "%s", config_path);
  }
  blog_config_defaults(&store->config);
}

static void blog_store_clear_content_unlocked(blog_store_s *store) {
  free(store->about_html_zh);
  store->about_html_zh = NULL;
  free(store->about_html_en);
  store->about_html_en = NULL;
  for (size_t i = 0; i < store->post_count; ++i)
    free_post(&store->posts[i]);
  free(store->posts);
  store->posts = NULL;
  store->post_count = 0;
}

static char *load_about_markdown(const char *path) {
  size_t about_len = 0;
  char *about_raw = read_entire_file(path, &about_len);
  if (!about_raw)
    return NULL;
  const char *ap = skip_bom(about_raw, &about_len);
  const char *tp = ap;
  size_t tlen = about_len;
  trim_span(&tp, &tlen);
  char *out = NULL;
  if (tlen > 0) {
    char *html_bstr = render_markdown_raw(tp, tlen, 0);
    out = xstrdup_n(html_bstr, fio_bstr_len(html_bstr));
    fio_bstr_free(html_bstr);
  }
  free(about_raw);
  return out;
}

void blog_store_destroy(blog_store_s *store) {
  fio_lock(&store->lock);
  blog_store_clear_content_unlocked(store);
  fio_unlock(&store->lock);
}

int blog_store_reload(blog_store_s *store) {
  blog_config_s new_cfg;
  blog_config_load(&new_cfg, store->config_path);

  /* Load content/about.md (zh/default) and content/about.en.md (en) */
  char about_path[512];
  snprintf(about_path, sizeof(about_path), "%s/about.md", new_cfg.content_dir);
  char *new_about_zh = load_about_markdown(about_path);
  snprintf(about_path, sizeof(about_path), "%s/about.en.md", new_cfg.content_dir);
  char *new_about_en = load_about_markdown(about_path);

  /* Load optional content/link-cards.json for ::link{url="..."} metadata */
  FIOBJ link_meta = FIOBJ_INVALID;
  char meta_path[512];
  snprintf(meta_path, sizeof(meta_path), "%s/link-cards.json", new_cfg.content_dir);
  size_t meta_len = 0;
  char *meta_raw = read_entire_file(meta_path, &meta_len);
  if (meta_raw) {
    size_t consumed = 0;
    link_meta = fiobj_json_parse2(meta_raw, meta_len, &consumed);
    free(meta_raw);
  }

  /* Scan markdown files in content/posts */
  blog_post_s *posts = NULL;
  size_t post_count = 0;
  size_t post_cap = 0;

  char file_path[512];
#ifdef _WIN32
  char pattern[512];
  snprintf(pattern, sizeof(pattern), "%s/posts/*.md", new_cfg.content_dir);
  WIN32_FIND_DATAA ffd;
  HANDLE hf = FindFirstFileA(pattern, &ffd);
  if (hf != INVALID_HANDLE_VALUE) {
    do {
      if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
        continue;
      if (ffd.cFileName[0] == '_')
        continue; /* Chiri convention: _draft files ignored */
      snprintf(file_path,
               sizeof(file_path),
               "%s/posts/%s",
               new_cfg.content_dir,
               ffd.cFileName);
      blog_post_s post;
      if (parse_post_file(file_path, ffd.cFileName, link_meta,
                          new_cfg.link_card ? 1 : 0,
                          new_cfg.katex ? 1 : 0,
                          &post) == 0) {
        if (post_count == post_cap) {
          size_t new_cap = post_cap ? post_cap * 2 : 16;
          blog_post_s *np = (blog_post_s *)realloc(posts, new_cap * sizeof(*posts));
          if (!np) {
            free_post(&post);
            continue;
          }
          posts = np;
          post_cap = new_cap;
        }
        posts[post_count++] = post;
      }
    } while (FindNextFileA(hf, &ffd));
    FindClose(hf);
  }
#else
  char dir_buf[512];
  snprintf(dir_buf, sizeof(dir_buf), "%s/posts", new_cfg.content_dir);
  DIR *d = opendir(dir_buf);
  if (d) {
    struct dirent *ent;
    while ((ent = readdir(d)) != NULL) {
      size_t n = strlen(ent->d_name);
      if (n <= 3 || strcmp(ent->d_name + n - 3, ".md") != 0)
        continue;
      if (ent->d_name[0] == '_')
        continue;
      snprintf(file_path, sizeof(file_path), "%s/%s", dir_buf, ent->d_name);
      blog_post_s post;
      if (parse_post_file(file_path, ent->d_name, link_meta,
                          new_cfg.link_card ? 1 : 0,
                          new_cfg.katex ? 1 : 0,
                          &post) == 0) {
        if (post_count == post_cap) {
          size_t new_cap = post_cap ? post_cap * 2 : 16;
          blog_post_s *np = (blog_post_s *)realloc(posts, new_cap * sizeof(*posts));
          if (!np) {
            free_post(&post);
            continue;
          }
          posts = np;
          post_cap = new_cap;
        }
        posts[post_count++] = post;
      }
    }
    closedir(d);
  }
#endif

  if (!FIOBJ_IS_INVALID(link_meta))
    fiobj_free(link_meta);

  if (post_count > 1)
    qsort(posts, post_count, sizeof(*posts), compare_posts_desc);

  uint64_t sig = compute_content_signature(store->config_path,
                                           new_cfg.content_dir,
                                           new_cfg.public_dir);

  fio_lock(&store->lock);
  blog_store_clear_content_unlocked(store);
  store->config = new_cfg;
  store->about_html_zh = new_about_zh;
  store->about_html_en = new_about_en;
  store->posts = posts;
  store->post_count = post_count;
  store->signature = sig;
  store->last_check_ms = fio_time_milli();
  fio_unlock(&store->lock);

  FIO_LOG_INFO("Loaded %zu post(s) from '%s/posts' (site: %s)",
               post_count,
               new_cfg.content_dir,
               new_cfg.site_title);
  return 0;
}

void blog_store_maybe_reload(blog_store_s *store) {
  int64_t now = fio_time_milli();
  fio_lock(&store->lock);
  int should_check = (!store->reloading && (now - store->last_check_ms >= 1000));
  uint64_t cur_sig = store->signature;
  char content_dir[256];
  char public_dir[256];
  memcpy(content_dir, store->config.content_dir, sizeof(content_dir));
  memcpy(public_dir, store->config.public_dir, sizeof(public_dir));
  if (should_check) {
    store->last_check_ms = now;
    store->reloading = 1;
  }
  fio_unlock(&store->lock);

  if (!should_check)
    return;

  uint64_t new_sig = compute_content_signature(store->config_path,
                                               content_dir,
                                               public_dir);
  if (new_sig != cur_sig) {
    FIO_LOG_INFO("Content or config change detected; hot-reloading blog...");
    blog_store_reload(store);
  }

  fio_lock(&store->lock);
  store->reloading = 0;
  fio_unlock(&store->lock);
}

const char *blog_store_about_html(const blog_store_s *store, blog_lang_e lang) {
  if (!store)
    return NULL;
  if (lang == BLOG_LANG_EN && store->about_html_en && store->about_html_en[0])
    return store->about_html_en;
  if (store->about_html_zh && store->about_html_zh[0])
    return store->about_html_zh;
  return store->about_html_en;
}

int blog_store_has_lang_variant(const blog_store_s *store,
                                const char *slug,
                                blog_lang_e lang) {
  if (!store || !slug)
    return 0;
  for (size_t i = 0; i < store->post_count; ++i) {
    if (store->posts[i].lang == lang && strcmp(store->posts[i].slug, slug) == 0)
      return 1;
  }
  return 0;
}

const blog_post_s *blog_store_find_post(const blog_store_s *store,
                                        const char *slug,
                                        size_t slug_len,
                                        blog_lang_e lang) {
  if (!store || !slug || !slug_len)
    return NULL;
  const blog_post_s *fallback = NULL;
  for (size_t i = 0; i < store->post_count; ++i) {
    if (strlen(store->posts[i].slug) == slug_len &&
        memcmp(store->posts[i].slug, slug, slug_len) == 0) {
      if (store->posts[i].lang == lang)
        return &store->posts[i];
      if (!fallback)
        fallback = &store->posts[i];
    }
  }
  return fallback;
}
