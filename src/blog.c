#include "blog.h"
#include "embed.h"
#include "html_enhance.h"
#include "markdown_ext.h"
#include "render.h"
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
  if (!text)
    text = "";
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
        if (!plain) {
          result = fio_bstr_write(result, raw_html + i, 1);
          i++;
          continue;
        }
        char *base_id = slugify_heading(plain, toc_count + 1);
        if (!base_id) {
          free(plain);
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

static int is_safe_image_url(const char *s, size_t len) {
  if (!s || len == 0 || len >= 512)
    return 0;
  if (s[0] == '/' && (len < 2 || s[1] != '/'))
    return 1;
  if (len > 8 && memcmp(s, "https://", 8) == 0)
    return 1;
  if (len > 7 && memcmp(s, "http://", 7) == 0)
    return 1;
  return 0;
}

static char *extract_first_img_src(const char *html) {
  if (!html)
    return NULL;
  const char *p = html;
  while ((p = strstr(p, "<img")) != NULL) {
    const char *tag_end = strchr(p, '>');
    if (!tag_end)
      break;
    const char *src = strstr(p, "src=\"");
    if (src && src < tag_end) {
      src += 5;
      const char *q = strchr(src, '"');
      if (q && q < tag_end && q > src) {
        size_t len = (size_t)(q - src);
        if (is_safe_image_url(src, len))
          return xstrdup_n(src, len);
      }
    }
    p = tag_end + 1;
  }
  return NULL;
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
  post->slug_len = slug_len;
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
        } else if ((klen == 11 && strncmp(k, "updatedDate", 11) == 0) ||
                   (klen == 7 && strncmp(k, "lastmod", 7) == 0) ||
                   (klen == 7 && strncmp(k, "updated", 7) == 0)) {
          free(post->updated_date_raw);
          post->updated_date_raw = xstrdup_n(v, vlen);
        } else if ((klen == 5 && strncmp(k, "image", 5) == 0) ||
                   (klen == 5 && strncmp(k, "cover", 5) == 0) ||
                   (klen == 7 && strncmp(k, "ogImage", 7) == 0)) {
          if (is_safe_image_url(v, vlen)) {
            free(post->image);
            post->image = xstrdup_n(v, vlen);
            if (klen == 5)
              post->has_cover = 1;
          }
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
    free(post->updated_date_raw);
    free(post->image);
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
  if (!post->updated_date_raw) {
    post->updated_date_raw = xstrdup("");
  }
  if (!post->title || !post->pub_date_raw || !post->description || !post->updated_date_raw) {
    free(raw);
    free(post->slug);
    free(post->title);
    free(post->description);
    free(post->pub_date_raw);
    free(post->updated_date_raw);
    free(post->image);
    memset(post, 0, sizeof(*post));
    return -1;
  }

  parse_date_parts(post->pub_date_raw, &post->year, &post->month, &post->day);

  size_t body_len = (size_t)(end - body);
  post->reading_minutes = estimate_reading_minutes(body, body_len);

  char *embedded = embed_preprocess_markdown(body, body_len, link_meta, enable_link_card);
  char *preprocessed = markdown_ext_preprocess(embedded, fio_bstr_len(embedded));
  fio_bstr_free(embedded);
  char *raw_html = render_markdown_raw(preprocessed, fio_bstr_len(preprocessed), enable_katex);
  fio_bstr_free(preprocessed);
  char *toc_html = inject_heading_ids_and_toc(raw_html,
                                              fio_bstr_len(raw_html),
                                              &post->toc,
                                              &post->toc_count);
  fio_bstr_free(raw_html);
  post->html = blog_enhance_post_html(toc_html, toc_html ? strlen(toc_html) : 0);
  free(toc_html);

  post->features = blog_detect_post_features(post->html, enable_katex);
  post->has_math = (post->features & BLOG_FEAT_MATH) ? 1 : 0;
  if (!post->image || !post->image[0]) {
    free(post->image);
    post->image = extract_first_img_src(post->html);
  }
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
  free(p->updated_date_raw);
  free(p->image);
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

  char path_buf[1024];
  int n;
  n = snprintf(path_buf, sizeof(path_buf), "%s/about.md", content_dir);
  if (n > 0 && (size_t)n < sizeof(path_buf))
    h = hash_file_meta(h, path_buf);
  n = snprintf(path_buf, sizeof(path_buf), "%s/about.en.md", content_dir);
  if (n > 0 && (size_t)n < sizeof(path_buf))
    h = hash_file_meta(h, path_buf);
  n = snprintf(path_buf, sizeof(path_buf), "%s/link-cards.json", content_dir);
  if (n > 0 && (size_t)n < sizeof(path_buf))
    h = hash_file_meta(h, path_buf);

  if (public_dir && public_dir[0]) {
    static const char *ASSET_FILES[] = {
        "css/fonts.css",
        "css/fonts.min.css",
        "css/global.css",
        "css/global.min.css",
        "css/post.css",
        "css/post.min.css",
        "js/chiri.js",
        "js/chiri.min.js",
        "js/post.js",
        "js/post.min.js",
        "js/lightbox.js",
        "js/lightbox.min.js",
        "js/embeds.js",
        "js/embeds.min.js",
        "js/footnotes.js",
        "js/footnotes.min.js",
        "js/widgets.js",
        "js/widgets.min.js",
        "js/search.js",
        "js/search.min.js",
        "js/hmr.js",
        "js/hmr.min.js",
        "vendor/katex/katex.min.css",
        "vendor/katex/katex.min.js",
    };
    for (size_t i = 0; i < sizeof(ASSET_FILES) / sizeof(ASSET_FILES[0]); ++i) {
      n = snprintf(path_buf, sizeof(path_buf), "%s/%s", public_dir, ASSET_FILES[i]);
      if (n > 0 && (size_t)n < sizeof(path_buf))
        h = hash_file_meta(h, path_buf);
    }
  }

#ifdef _WIN32
  char pattern[512];
  n = snprintf(pattern, sizeof(pattern), "%s/posts/*.md", content_dir);
  if (n > 0 && (size_t)n < sizeof(pattern)) {
    WIN32_FIND_DATAA ffd;
    HANDLE hf = FindFirstFileA(pattern, &ffd);
    if (hf != INVALID_HANDLE_VALUE) {
      do {
        if (!(ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
          n = snprintf(path_buf,
                       sizeof(path_buf),
                       "%s/posts/%s",
                       content_dir,
                       ffd.cFileName);
          if (n > 0 && (size_t)n < sizeof(path_buf))
            h = hash_file_meta(h, path_buf);
        }
      } while (FindNextFileA(hf, &ffd));
      FindClose(hf);
    }
  }
#else
  char dir_buf[512];
  n = snprintf(dir_buf, sizeof(dir_buf), "%s/posts", content_dir);
  if (n > 0 && (size_t)n < sizeof(dir_buf)) {
    DIR *d = opendir(dir_buf);
    if (d) {
      struct dirent *ent;
      while ((ent = readdir(d)) != NULL) {
        size_t fn_len = strlen(ent->d_name);
        if (fn_len > 3 && strcmp(ent->d_name + fn_len - 3, ".md") == 0) {
          n = snprintf(path_buf, sizeof(path_buf), "%s/%s", dir_buf, ent->d_name);
          if (n > 0 && (size_t)n < sizeof(path_buf))
            h = hash_file_meta(h, path_buf);
        }
      }
      closedir(d);
    }
  }
#endif
  return h;
}

/* Prefer pre-minified asset when present and not older than its readable source. */
static const char *pick_asset_url(const char *public_dir,
                                  const char *src_rel,
                                  const char *min_rel,
                                  const char *src_url,
                                  const char *min_url) {
  if (!public_dir || !public_dir[0])
    return src_url;
  char src_path[1024];
  char min_path[1024];
  int n1 = snprintf(src_path, sizeof(src_path), "%s/%s", public_dir, src_rel);
  int n2 = snprintf(min_path, sizeof(min_path), "%s/%s", public_dir, min_rel);
  if (n1 <= 0 || (size_t)n1 >= sizeof(src_path) || n2 <= 0 ||
      (size_t)n2 >= sizeof(min_path))
    return src_url;

  struct stat min_st;
  if (stat(min_path, &min_st) != 0)
    return src_url;
  struct stat src_st;
  if (stat(src_path, &src_st) == 0 && min_st.st_mtime < src_st.st_mtime)
    return src_url;
  return min_url;
}

static void resolve_asset_paths(const char *public_dir, blog_asset_paths_s *out) {
  out->fonts_css = pick_asset_url(public_dir,
                                  "css/fonts.css",
                                  "css/fonts.min.css",
                                  "/css/fonts.css",
                                  "/css/fonts.min.css");
  out->global_css = pick_asset_url(public_dir,
                                   "css/global.css",
                                   "css/global.min.css",
                                   "/css/global.css",
                                   "/css/global.min.css");
  out->post_css = pick_asset_url(public_dir,
                                 "css/post.css",
                                 "css/post.min.css",
                                 "/css/post.css",
                                 "/css/post.min.css");
  out->bangumi_css = pick_asset_url(public_dir,
                                    "css/bangumi.css",
                                    "css/bangumi.min.css",
                                    "/css/bangumi.css",
                                    "/css/bangumi.min.css");
  out->music_css = pick_asset_url(public_dir,
                                  "css/music.css",
                                  "css/music.min.css",
                                  "/css/music.css",
                                  "/css/music.min.css");
  out->chiri_js = pick_asset_url(public_dir,
                                 "js/chiri.js",
                                 "js/chiri.min.js",
                                 "/js/chiri.js",
                                 "/js/chiri.min.js");
  out->post_js = pick_asset_url(public_dir,
                                "js/post.js",
                                "js/post.min.js",
                                "/js/post.js",
                                "/js/post.min.js");
  out->lightbox_js = pick_asset_url(public_dir,
                                    "js/lightbox.js",
                                    "js/lightbox.min.js",
                                    "/js/lightbox.js",
                                    "/js/lightbox.min.js");
  out->embeds_js = pick_asset_url(public_dir,
                                  "js/embeds.js",
                                  "js/embeds.min.js",
                                  "/js/embeds.js",
                                  "/js/embeds.min.js");
  out->footnotes_js = pick_asset_url(public_dir,
                                     "js/footnotes.js",
                                     "js/footnotes.min.js",
                                     "/js/footnotes.js",
                                     "/js/footnotes.min.js");
  out->widgets_js = pick_asset_url(public_dir,
                                   "js/widgets.js",
                                   "js/widgets.min.js",
                                   "/js/widgets.js",
                                   "/js/widgets.min.js");
  out->search_js = pick_asset_url(public_dir,
                                  "js/search.js",
                                  "js/search.min.js",
                                  "/js/search.js",
                                  "/js/search.min.js");
  out->bangumi_js = pick_asset_url(public_dir,
                                   "js/bangumi.js",
                                   "js/bangumi.min.js",
                                   "/js/bangumi.js",
                                   "/js/bangumi.min.js");
  out->music_js = pick_asset_url(public_dir,
                                 "js/music.js",
                                 "js/music.min.js",
                                 "/js/music.js",
                                 "/js/music.min.js");
  out->hmr_js = pick_asset_url(public_dir,
                               "js/hmr.js",
                               "js/hmr.min.js",
                               "/js/hmr.js",
                               "/js/hmr.min.js");
}

/* *****************************************************************************
Pre-rendered Response & Snapshot Lifecycle
***************************************************************************** */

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
  dst->body = xstrdup_n(bstr, len);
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

static char *fiobj_dup_hash_str(FIOBJ obj, const char *key, size_t key_len) {
  FIOBJ v = fiobj_hash_get2(obj, key, key_len);
  if (!FIOBJ_TYPE_IS(v, FIOBJ_T_STRING))
    return NULL;
  fio_str_info_s s = fiobj2cstr(v);
  if (!s.buf || !s.len)
    return NULL;
  return xstrdup_n(s.buf, s.len);
}

static int is_safe_media_url(const char *url) {
  if (!url || !url[0])
    return 0;
  if (strncmp(url, "https://", 8) == 0 || strncmp(url, "http://", 7) == 0)
    return 1;
  if (url[0] == '/' && url[1] != '/')
    return 1;
  return 0;
}

static void free_music_tracks(blog_music_track_s *tracks, size_t count) {
  for (size_t i = 0; i < count; ++i) {
    free(tracks[i].name);
    free(tracks[i].artist);
    free(tracks[i].url);
    free(tracks[i].cover);
    free(tracks[i].lrc);
  }
  free(tracks);
}

static void load_music_playlist(blog_snapshot_s *snap) {
  if (!snap->config.music_enabled || !snap->config.music_local_enabled)
    return;
  const char *rel = snap->config.music_playlist_url;
  if (!rel || rel[0] != '/' || strstr(rel, "..") != NULL)
    return;

  char path[1024];
  int n = snprintf(path, sizeof(path), "%s%s", snap->config.public_dir, rel);
  if (n <= 0 || (size_t)n >= sizeof(path))
    return;

  size_t raw_len = 0;
  char *raw = read_entire_file(path, &raw_len);
  if (!raw)
    return;

  size_t consumed = 0;
  FIOBJ root = fiobj_json_parse2(raw, raw_len, &consumed);
  free(raw);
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

    tracks[out_n].name = name ? name : xstrdup_n("Unknown", 7);
    tracks[out_n].artist = artist ? artist : xstrdup_n("", 0);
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
    free_post(&snap->posts[i]);
  free(snap->posts);
  free_music_tracks(snap->music_tracks, snap->music_track_count);
  free(snap);
}

/* *****************************************************************************
Public Store API
***************************************************************************** */

void blog_store_init(blog_store_s *store, const char *config_path, int no_reload) {
  memset(store, 0, sizeof(*store));
  fio_thread_mutex_init(&store->lock);
  store->no_reload = no_reload ? 1 : 0;
  if (config_path) {
    snprintf(store->config_path, sizeof(store->config_path), "%s", config_path);
  }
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
  fio_thread_mutex_lock(&store->lock);
  blog_snapshot_s *old = store->current;
  store->current = NULL;
  fio_thread_mutex_unlock(&store->lock);
  fio_thread_mutex_destroy(&store->lock);
  if (old && fio_atomic_sub_fetch(&old->refcount, 1) == 0)
    blog_snapshot_free(old);
}

int blog_store_reload(blog_store_s *store) {
  blog_snapshot_s *snap = (blog_snapshot_s *)calloc(1, sizeof(*snap));
  if (!snap)
    return -1;
  snap->refcount = 1; /* owned by store->current */
  snap->dev_mode = store->no_reload ? 0 : 1;

  blog_config_load(&snap->config, store->config_path);
  resolve_asset_paths(snap->config.public_dir, &snap->assets);

  /* Load content/about.md (zh/default) and content/about.en.md (en) */
  char about_path[1024];
  int n = snprintf(about_path, sizeof(about_path), "%s/about.md", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(about_path))
    snap->about_html_zh = load_about_markdown(about_path);
  n = snprintf(about_path, sizeof(about_path), "%s/about.en.md", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(about_path))
    snap->about_html_en = load_about_markdown(about_path);

  /* Load optional content/link-cards.json for ::link{url="..."} metadata */
  FIOBJ link_meta = FIOBJ_INVALID;
  char meta_path[1024];
  n = snprintf(meta_path, sizeof(meta_path), "%s/link-cards.json", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(meta_path)) {
    size_t meta_len = 0;
    char *meta_raw = read_entire_file(meta_path, &meta_len);
    if (meta_raw) {
      size_t consumed = 0;
      link_meta = fiobj_json_parse2(meta_raw, meta_len, &consumed);
      free(meta_raw);
    }
  }

  /* Scan markdown files in content/posts */
  blog_post_s *posts = NULL;
  size_t post_count = 0;
  size_t post_cap = 0;

  char file_path[1024];
#ifdef _WIN32
  char pattern[512];
  n = snprintf(pattern, sizeof(pattern), "%s/posts/*.md", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(pattern)) {
    WIN32_FIND_DATAA ffd;
    HANDLE hf = FindFirstFileA(pattern, &ffd);
    if (hf != INVALID_HANDLE_VALUE) {
      do {
        if (ffd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)
          continue;
        if (ffd.cFileName[0] == '_')
          continue; /* Chiri convention: _draft files ignored */
        n = snprintf(file_path,
                     sizeof(file_path),
                     "%s/posts/%s",
                     snap->config.content_dir,
                     ffd.cFileName);
        if (n <= 0 || (size_t)n >= sizeof(file_path))
          continue;
        blog_post_s post;
        if (parse_post_file(file_path,
                            ffd.cFileName,
                            link_meta,
                            snap->config.link_card ? 1 : 0,
                            snap->config.katex ? 1 : 0,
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
  }
#else
  char dir_buf[512];
  n = snprintf(dir_buf, sizeof(dir_buf), "%s/posts", snap->config.content_dir);
  if (n > 0 && (size_t)n < sizeof(dir_buf)) {
    DIR *d = opendir(dir_buf);
    if (d) {
      struct dirent *ent;
      while ((ent = readdir(d)) != NULL) {
        size_t fn_len = strlen(ent->d_name);
        if (fn_len <= 3 || strcmp(ent->d_name + fn_len - 3, ".md") != 0)
          continue;
        if (ent->d_name[0] == '_')
          continue;
        n = snprintf(file_path, sizeof(file_path), "%s/%s", dir_buf, ent->d_name);
        if (n <= 0 || (size_t)n >= sizeof(file_path))
          continue;
        blog_post_s post;
        if (parse_post_file(file_path,
                            ent->d_name,
                            link_meta,
                            snap->config.link_card ? 1 : 0,
                            snap->config.katex ? 1 : 0,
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
  }
#endif

  if (!FIOBJ_IS_INVALID(link_meta))
    fiobj_free(link_meta);

  if (post_count > 1)
    qsort(posts, post_count, sizeof(*posts), compare_posts_desc);

  snap->posts = posts;
  snap->post_count = post_count;
  snap->signature = compute_content_signature(store->config_path,
                                              snap->config.content_dir,
                                              snap->config.public_dir);

  build_slug_table(snap);
  load_music_playlist(snap);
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
  uint64_t new_sig = compute_content_signature(store->config_path,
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
