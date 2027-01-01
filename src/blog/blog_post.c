#include "blog_internal.h"
#include "embed.h"
#include "html_enhance.h"
#include "markdown_ext.h"
#include "../../third_party/md4c/md4c-html.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

static char *xstrdup(const char *s) {
  if (!s)
    return blog_xstrdup_n("", 0);
  return blog_xstrdup_n(s, strlen(s));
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

static void unquote_span(const char **p, size_t *len) {
  blog_trim_span(p, len);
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

/* Strip HTML tags and decode entities using facil.io to get clean TOC label */
static char *strip_html_text(const char *html, size_t len) {
  char *stripped = (char *)malloc(len + 1);
  if (!stripped)
    return xstrdup("");
  size_t w = 0;
  int in_tag = 0;
  for (size_t i = 0; i < len; ++i) {
    if (html[i] == '<') {
      in_tag = 1;
    } else if (html[i] == '>') {
      in_tag = 0;
    } else if (!in_tag) {
      stripped[w++] = html[i];
    }
  }
  char *decoded = fio_bstr_write_html_unescape(NULL, stripped, w);
  free(stripped);
  if (!decoded)
    return xstrdup("");
  char *out = blog_xstrdup_n(decoded, fio_bstr_len(decoded));
  fio_bstr_free(decoded);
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
  char *copy = blog_xstrdup_n(result, fio_bstr_len(result));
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
        if (blog_is_safe_url(src, len))
          return blog_xstrdup_n(src, len);
      }
    }
    p = tag_end + 1;
  }
  return NULL;
}

int blog_parse_post_file(const char *filepath,
                           const char *filename,
                           FIOBJ link_meta,
                           int enable_link_card,
                           int enable_katex,
                           blog_post_s *post) {
  memset(post, 0, sizeof(*post));
  char *raw = fio_bstr_readfile(NULL, filepath, 0, 16 * 1024 * 1024);
  if (!raw) {
    /* fio_bstr_readfile returns NULL for 0-byte files; keep empty posts valid. */
    struct stat st;
    if (stat(filepath, &st) == 0 && st.st_size == 0)
      raw = fio_bstr_write(NULL, "", 0);
    else
      return -1;
  }
  size_t raw_len = fio_bstr_len(raw);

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
  post->slug = blog_xstrdup_n(filename, slug_len);
  post->slug_len = slug_len;
  if (!post->slug) {
    fio_bstr_free(raw);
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
      blog_trim_span(&t, &tlen);

      if (tlen == 3 && memcmp(t, "---", 3) == 0) {
        body = nl ? (nl + 1) : end;
        break;
      }

      const char *colon = (const char *)memchr(t, ':', tlen);
      if (colon) {
        const char *k = t;
        size_t klen = (size_t)(colon - t);
        blog_trim_span(&k, &klen);

        const char *v = colon + 1;
        size_t vlen = (size_t)((t + tlen) - v);
        unquote_span(&v, &vlen);

        if (klen == 5 && strncmp(k, "title", 5) == 0) {
          free(post->title);
          post->title = blog_xstrdup_n(v, vlen);
        } else if ((klen == 7 && strncmp(k, "pubDate", 7) == 0) ||
                   (klen == 4 && strncmp(k, "date", 4) == 0)) {
          free(post->pub_date_raw);
          post->pub_date_raw = blog_xstrdup_n(v, vlen);
        } else if ((klen == 11 && strncmp(k, "updatedDate", 11) == 0) ||
                   (klen == 7 && strncmp(k, "lastmod", 7) == 0) ||
                   (klen == 7 && strncmp(k, "updated", 7) == 0)) {
          free(post->updated_date_raw);
          post->updated_date_raw = blog_xstrdup_n(v, vlen);
        } else if ((klen == 5 && strncmp(k, "image", 5) == 0) ||
                   (klen == 5 && strncmp(k, "cover", 5) == 0) ||
                   (klen == 7 && strncmp(k, "ogImage", 7) == 0)) {
          if (blog_is_safe_url(v, vlen)) {
            free(post->image);
            post->image = blog_xstrdup_n(v, vlen);
            if (klen == 5)
              post->has_cover = 1;
          }
        } else if (klen == 11 && strncmp(k, "description", 11) == 0) {
          free(post->description);
          post->description = blog_xstrdup_n(v, vlen);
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
    fio_bstr_free(raw);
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
    fio_bstr_free(raw);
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
  fio_bstr_free(raw);
  return 0;
}

void blog_free_post(blog_post_s *p) {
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

int blog_compare_posts_desc(const void *a_, const void *b_) {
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

char *blog_load_about_markdown(const char *path) {
  char *about_raw = fio_bstr_readfile(NULL, path, 0, 4 * 1024 * 1024);
  if (!about_raw)
    return NULL;
  size_t about_len = fio_bstr_len(about_raw);
  const char *ap = skip_bom(about_raw, &about_len);
  const char *tp = ap;
  size_t tlen = about_len;
  blog_trim_span(&tp, &tlen);
  char *out = NULL;
  if (tlen > 0) {
    char *html_bstr = render_markdown_raw(tp, tlen, 0);
    out = blog_xstrdup_n(html_bstr, fio_bstr_len(html_bstr));
    fio_bstr_free(html_bstr);
  }
  fio_bstr_free(about_raw);
  return out;
}
