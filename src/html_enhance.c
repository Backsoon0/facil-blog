#include "html_enhance.h"
#include "fio_runtime.h"

#include <ctype.h>
#include <stdlib.h>
#include <string.h>

static char *xstrdup_n(const char *s, size_t n) {
  char *p = (char *)malloc(n + 1);
  if (!p)
    return NULL;
  if (n && s)
    memcpy(p, s, n);
  p[n] = '\0';
  return p;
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

static int ascii_ci_eq(const char *a, size_t alen, const char *b) {
  size_t blen = strlen(b);
  if (alen != blen)
    return 0;
  for (size_t i = 0; i < alen; ++i) {
    if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
      return 0;
  }
  return 1;
}

/* *****************************************************************************
Monochrome Syntax Highlighter (runs once at snapshot build time, 0 client CPU)
***************************************************************************** */

static int is_highlight_lang(const char *lang, size_t len) {
  static const char *const LANGS[] = {
      "c", "cpp", "h", "js", "ts", "sh", "bash",
      "py", "python", "rust", "go", "json", "css",
  };
  for (size_t i = 0; i < sizeof(LANGS) / sizeof(LANGS[0]); ++i) {
    if (ascii_ci_eq(lang, len, LANGS[i]))
      return 1;
  }
  return 0;
}

static int is_hl_keyword(const char *tok, size_t len) {
  static const char *const KEYWORDS[] = {
      "auto", "break", "case", "char", "const", "continue", "default", "do",
      "double", "else", "enum", "extern", "float", "for", "goto", "if",
      "inline", "int", "long", "register", "restrict", "return", "short",
      "signed", "sizeof", "static", "struct", "switch", "typedef", "union",
      "unsigned", "void", "volatile", "while", "bool", "true", "false", "NULL",
      "size_t", "ssize_t", "uint8_t", "uint16_t", "uint32_t", "uint64_t",
      "int64_t", "function", "let", "var", "async", "await", "import", "export",
      "from", "class", "new", "try", "catch", "throw", "def", "elif", "None",
      "True", "False", "fn", "pub", "impl", "match", "use", "mod", "mut",
      "crate", "type", "interface",
  };
  for (size_t i = 0; i < sizeof(KEYWORDS) / sizeof(KEYWORDS[0]); ++i) {
    if (strlen(KEYWORDS[i]) == len && memcmp(tok, KEYWORDS[i], len) == 0)
      return 1;
  }
  return 0;
}

static int is_preproc_directive(const char *s, size_t len) {
  static const char *const DIRS[] = {
      "include", "define", "ifdef", "ifndef", "endif",
      "if", "else", "elif", "undef", "pragma",
  };
  size_t i = 0;
  while (i < len && (s[i] == ' ' || s[i] == '\t'))
    i++;
  size_t ws = i;
  while (i < len && isalpha((unsigned char)s[i]))
    i++;
  size_t wlen = i - ws;
  if (wlen == 0)
    return 0;
  for (size_t k = 0; k < sizeof(DIRS) / sizeof(DIRS[0]); ++k) {
    if (strlen(DIRS[k]) == wlen && memcmp(s + ws, DIRS[k], wlen) == 0)
      return 1;
  }
  return 0;
}

/* Tokenize already-HTML-escaped code inside <code>...</code> */
static char *append_highlighted_code(char *out, const char *s, size_t len) {
  size_t i = 0;
  while (i < len) {
    /* Line comment // ... */
    if (i + 1 < len && s[i] == '/' && s[i + 1] == '/') {
      size_t start = i;
      while (i < len && s[i] != '\n')
        i++;
      out = fio_bstr_write(out, "<span class=\"tok-comment\">", 26);
      out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, "</span>", 7);
      continue;
    }
    /* Block comment */
    if (i + 1 < len && s[i] == '/' && s[i + 1] == '*') {
      size_t start = i;
      i += 2;
      while (i + 1 < len && !(s[i] == '*' && s[i + 1] == '/'))
        i++;
      if (i + 1 < len)
        i += 2;
      else
        i = len;
      out = fio_bstr_write(out, "<span class=\"tok-comment\">", 26);
      out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, "</span>", 7);
      continue;
    }
    /* C preprocessor line #include / #define / ... */
    if (s[i] == '#' && is_preproc_directive(s + i + 1, len - (i + 1))) {
      size_t start = i;
      while (i < len && s[i] != '\n')
        i++;
      out = fio_bstr_write(out, "<span class=\"tok-keyword\">", 26);
      out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, "</span>", 7);
      continue;
    }
    /* HTML-escaped double-quoted string &quot;...&quot; */
    if (i + 6 <= len && memcmp(s + i, "&quot;", 6) == 0) {
      size_t start = i;
      i += 6;
      while (i < len) {
        if (s[i] == '\\' && i + 1 < len) {
          if (i + 7 <= len && memcmp(s + i + 1, "&quot;", 6) == 0)
            i += 7;
          else
            i += 2;
          continue;
        }
        if (i + 6 <= len && memcmp(s + i, "&quot;", 6) == 0) {
          i += 6;
          break;
        }
        if (s[i] == '\n')
          break;
        i++;
      }
      out = fio_bstr_write(out, "<span class=\"tok-string\">", 25);
      out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, "</span>", 7);
      continue;
    }
    /* Single-quoted string '...' */
    if (s[i] == '\'') {
      size_t start = i;
      i++;
      while (i < len) {
        if (s[i] == '\\' && i + 1 < len) {
          i += 2;
          continue;
        }
        if (s[i] == '\'') {
          i++;
          break;
        }
        if (s[i] == '\n')
          break;
        i++;
      }
      out = fio_bstr_write(out, "<span class=\"tok-string\">", 25);
      out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, "</span>", 7);
      continue;
    }
    /* Other HTML entities (&lt;, &gt;, &amp;, etc.) passed verbatim */
    if (s[i] == '&') {
      size_t start = i;
      size_t j = i + 1;
      while (j < len && j - start < 12 && (isalnum((unsigned char)s[j]) || s[j] == '#'))
        j++;
      if (j < len && s[j] == ';') {
        out = fio_bstr_write(out, s + start, (j + 1) - start);
        i = j + 1;
        continue;
      }
    }
    /* Number literal */
    if (isdigit((unsigned char)s[i])) {
      size_t start = i;
      if (s[i] == '0' && i + 1 < len && (s[i + 1] == 'x' || s[i + 1] == 'X')) {
        i += 2;
        while (i < len && isxdigit((unsigned char)s[i]))
          i++;
      } else {
        while (i < len && isdigit((unsigned char)s[i]))
          i++;
        if (i + 1 < len && s[i] == '.' && isdigit((unsigned char)s[i + 1])) {
          i++;
          while (i < len && isdigit((unsigned char)s[i]))
            i++;
        }
      }
      out = fio_bstr_write(out, "<span class=\"tok-number\">", 25);
      out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, "</span>", 7);
      continue;
    }
    /* Identifier / Keyword */
    if (isalpha((unsigned char)s[i]) || s[i] == '_') {
      size_t start = i;
      while (i < len && (isalnum((unsigned char)s[i]) || s[i] == '_'))
        i++;
      size_t tlen = i - start;
      if (is_hl_keyword(s + start, tlen)) {
        out = fio_bstr_write(out, "<span class=\"tok-keyword\">", 26);
        out = fio_bstr_write(out, s + start, tlen);
        out = fio_bstr_write(out, "</span>", 7);
      } else {
        out = fio_bstr_write(out, s + start, tlen);
      }
      continue;
    }
    out = fio_bstr_write(out, s + i, 1);
    i++;
  }
  return out;
}

/* *****************************************************************************
HTML Tag Attribute Helpers, Copy-Code Wrapper & Image Figure Enhancer
***************************************************************************** */

static int find_html_attr(const char *tag,
                          size_t tag_len,
                          const char *attr,
                          const char **val_out,
                          size_t *val_len_out) {
  size_t alen = strlen(attr);
  size_t i = 0;
  while (i < tag_len) {
    while (i < tag_len && tag[i] != ' ' && tag[i] != '\t' && tag[i] != '\n')
      i++;
    while (i < tag_len && (tag[i] == ' ' || tag[i] == '\t' || tag[i] == '\n'))
      i++;
    if (i >= tag_len || tag[i] == '>' || tag[i] == '/')
      break;
    size_t ks = i;
    while (i < tag_len && (isalnum((unsigned char)tag[i]) || tag[i] == '-' || tag[i] == '_'))
      i++;
    size_t klen = i - ks;
    const char *vs = NULL;
    size_t vlen = 0;
    if (i < tag_len && tag[i] == '=') {
      i++;
      if (i < tag_len && (tag[i] == '"' || tag[i] == '\'')) {
        char q = tag[i++];
        vs = tag + i;
        while (i < tag_len && tag[i] != q)
          i++;
        vlen = (size_t)((tag + i) - vs);
        if (i < tag_len)
          i++;
      } else {
        vs = tag + i;
        while (i < tag_len && tag[i] != ' ' && tag[i] != '\t' && tag[i] != '>')
          i++;
        vlen = (size_t)((tag + i) - vs);
      }
    }
    if (klen == alen && ascii_ci_eq(tag + ks, klen, attr)) {
      if (val_out)
        *val_out = vs;
      if (val_len_out)
        *val_len_out = vlen;
      return 1;
    }
  }
  return 0;
}

static char *append_enhanced_img(char *out,
                                 const char *img_tag,
                                 size_t tag_len,
                                 int allow_preview) {
  int has_loading = find_html_attr(img_tag, tag_len, "loading", NULL, NULL);
  int has_preview = find_html_attr(img_tag, tag_len, "data-preview", NULL, NULL);
  if (has_loading && (!allow_preview || has_preview)) {
    return fio_bstr_write(out, img_tag, tag_len);
  }
  size_t close_pos = tag_len;
  int self_close = 0;
  if (close_pos > 0 && img_tag[close_pos - 1] == '>') {
    close_pos--;
    if (close_pos > 0 && img_tag[close_pos - 1] == '/') {
      close_pos--;
      self_close = 1;
    }
  }
  out = fio_bstr_write(out, img_tag, close_pos);
  if (!has_loading)
    out = fio_bstr_write(out, " loading=\"lazy\"", 15);
  if (allow_preview && !has_preview)
    out = fio_bstr_write(out, " data-preview=\"true\"", 20);
  if (self_close)
    out = fio_bstr_write(out, " />", 3);
  else
    out = fio_bstr_write(out, ">", 1);
  return out;
}

static const char COPY_BTN_HTML[] =
    "<button type=\"button\" class=\"copy-button\" data-copy-state=\"idle\" "
    "aria-label=\"Copy code\" title=\"Copy code\">"
    "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\" width=\"14\" height=\"14\" fill=\"currentColor\">"
    "<path d=\"M0 6.75C0 5.784.784 5 1.75 5h1.5a.75.75 0 0 1 0 1.5h-1.5a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-1.5a.75.75 0 0 1 1.5 0v1.5A1.75 1.75 0 0 1 9.25 16h-7.5A1.75 1.75 0 0 1 0 14.25Z\"></path>"
    "<path d=\"M5 1.75C5 .784 5.784 0 6.75 0h7.5C15.216 0 16 .784 16 1.75v7.5A1.75 1.75 0 0 1 14.25 11h-7.5A1.75 1.75 0 0 1 5 9.25Zm1.75-.25a.25.25 0 0 0-.25.25v7.5c0 .138.112.25.25.25h7.5a.25.25 0 0 0 .25-.25v-7.5a.25.25 0 0 0-.25-.25Z\"></path>"
    "</svg></button>";

static int has_card_class(const char *tag, size_t len) {
  const char *cls = NULL;
  size_t clen = 0;
  if (!find_html_attr(tag, len, "class", &cls, &clen) || !cls || !clen)
    return 0;
  for (size_t i = 0; i < clen; ++i) {
    if (i + 9 <= clen && memcmp(cls + i, "link-card", 9) == 0)
      return 1;
    if (i + 10 <= clen && memcmp(cls + i, "neodb-card", 10) == 0)
      return 1;
    if (i + 12 <= clen && memcmp(cls + i, "gc-container", 12) == 0)
      return 1;
  }
  return 0;
}

char *blog_enhance_post_html(const char *html, size_t len) {
  if (!html || !len)
    return xstrdup_n("", 0);

  char *out = NULL;
  size_t i = 0;
  int anchor_depth = 0;
  int card_div_depth = 0;

  while (i < len) {
    /* 1. <pre><code ...>...</code></pre> -> copy wrapper + monochrome syntax highlight */
    if (i + 11 <= len && memcmp(html + i, "<pre><code", 10) == 0 &&
        (html[i + 10] == '>' || html[i + 10] == ' ')) {
      const char *code_gt = (const char *)memchr(html + i + 10, '>', len - (i + 10));
      if (code_gt) {
        const char *code_body = code_gt + 1;
        const char *close_code = strstr(code_body, "</code></pre>");
        if (close_code) {
          size_t open_code_len = (size_t)((code_gt + 1) - (html + i + 5));
          size_t body_len = (size_t)(close_code - code_body);

          int do_hl = 0;
          const char *cls = NULL;
          size_t clen = 0;
          if (find_html_attr(html + i + 5, open_code_len, "class", &cls, &clen) &&
              cls && clen > 9 && memcmp(cls, "language-", 9) == 0) {
            const char *lang = cls + 9;
            size_t llen = clen - 9;
            const char *sp = (const char *)memchr(lang, ' ', llen);
            if (sp)
              llen = (size_t)(sp - lang);
            do_hl = is_highlight_lang(lang, llen);
          }

          out = fio_bstr_write(out, "<div class=\"copy-code-wrapper\"><pre class=\"copy-code-block\">", 60);
          out = fio_bstr_write(out, html + i + 5, open_code_len);
          if (do_hl)
            out = append_highlighted_code(out, code_body, body_len);
          else
            out = fio_bstr_write(out, code_body, body_len);
          out = fio_bstr_write(out, "</code></pre>", 13);
          out = fio_bstr_write(out, COPY_BTN_HTML, sizeof(COPY_BTN_HTML) - 1);
          out = fio_bstr_write(out, "</div>", 6);

          i = (size_t)((close_code + 13) - html);
          continue;
        }
      }
    }

    /* 2. Standalone <p><img ...></p> -> <figure><img ...><figcaption>...</figcaption></figure> */
    if (anchor_depth == 0 && card_div_depth == 0 &&
        i + 8 <= len && memcmp(html + i, "<p><img ", 8) == 0) {
      const char *img_start = html + i + 3;
      const char *img_gt = (const char *)memchr(img_start, '>', len - (i + 3));
      if (img_gt && (size_t)((img_gt + 1) - html) + 4 <= len &&
          memcmp(img_gt + 1, "</p>", 4) == 0) {
        size_t img_len = (size_t)((img_gt + 1) - img_start);
        const char *alt = NULL;
        size_t alt_len = 0;
        int has_alt = find_html_attr(img_start, img_len, "alt", &alt, &alt_len);
        if (has_alt && alt) {
          trim_span(&alt, &alt_len);
        } else {
          alt_len = 0;
        }
        if (alt_len > 0) {
          out = fio_bstr_write(out, "<figure>", 8);
          out = append_enhanced_img(out, img_start, img_len, 1);
          out = fio_bstr_write(out, "<figcaption>", 12);
          out = fio_bstr_write(out, alt, alt_len);
          out = fio_bstr_write(out, "</figcaption></figure>", 22);
        } else {
          out = fio_bstr_write(out, "<p>", 3);
          out = append_enhanced_img(out, img_start, img_len, 1);
          out = fio_bstr_write(out, "</p>", 4);
        }
        i = (size_t)((img_gt + 5) - html);
        continue;
      }
    }

    /* 3. Track <a> and card <div> nesting so card thumbnails never get data-preview */
    if (html[i] == '<') {
      if (i + 2 < len && html[i + 1] == 'a' && (html[i + 2] == ' ' || html[i + 2] == '>')) {
        anchor_depth++;
      } else if (i + 4 <= len && memcmp(html + i, "</a>", 4) == 0) {
        if (anchor_depth > 0)
          anchor_depth--;
      } else if (i + 4 < len && memcmp(html + i, "<div", 4) == 0 &&
                 (html[i + 4] == ' ' || html[i + 4] == '>')) {
        const char *gt = (const char *)memchr(html + i, '>', len - i);
        if (gt) {
          if (card_div_depth > 0 || has_card_class(html + i, (size_t)((gt + 1) - (html + i))))
            card_div_depth++;
        }
      } else if (i + 6 <= len && memcmp(html + i, "</div>", 6) == 0) {
        if (card_div_depth > 0)
          card_div_depth--;
      } else if (i + 5 <= len && memcmp(html + i, "<img ", 5) == 0) {
        const char *gt = (const char *)memchr(html + i, '>', len - i);
        if (gt) {
          size_t img_len = (size_t)((gt + 1) - (html + i));
          out = append_enhanced_img(out, html + i, img_len, anchor_depth == 0 && card_div_depth == 0);
          i += img_len;
          continue;
        }
      }
    }

    out = fio_bstr_write(out, html + i, 1);
    i++;
  }

  if (!out)
    out = fio_bstr_write(NULL, "", 0);
  char *copy = xstrdup_n(out, fio_bstr_len(out));
  fio_bstr_free(out);
  return copy;
}

unsigned int blog_detect_post_features(const char *html, int enable_katex) {
  unsigned int features = 0;
  if (!html)
    return 0;
  if (enable_katex && strstr(html, "<x-equation") != NULL)
    features |= BLOG_FEAT_MATH;
  if (strstr(html, "data-preview=\"true\"") != NULL)
    features |= BLOG_FEAT_IMAGES;
  if (strstr(html, "gc-container") != NULL ||
      strstr(html, "twitter-tweet") != NULL ||
      strstr(html, "neodb-card-container") != NULL)
    features |= BLOG_FEAT_EMBEDS;
  if (strstr(html, "data-footnote-ref") != NULL ||
      strstr(html, "data-footnote-backref") != NULL)
    features |= BLOG_FEAT_FOOTNOTES;
  if (strstr(html, "<chiri-counter") != NULL ||
      strstr(html, "<chiri-tag") != NULL)
    features |= BLOG_FEAT_WIDGETS;
  return features;
}
