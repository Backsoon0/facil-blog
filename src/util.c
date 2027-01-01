#include "util.h"

#include <ctype.h>
#include <stdlib.h>

char *blog_xstrdup_n(const char *s, size_t n) {
  char *p = (char *)malloc(n + 1);
  if (!p)
    return NULL;
  if (n > 0 && s)
    memcpy(p, s, n);
  p[n] = '\0';
  return p;
}

void blog_trim_span(const char **p, size_t *len) {
  while (*len > 0 && (**p == ' ' || **p == '\t' || **p == '\r' || **p == '\n')) {
    (*p)++;
    (*len)--;
  }
  while (*len > 0 && ((*p)[*len - 1] == ' ' || (*p)[*len - 1] == '\t' ||
                      (*p)[*len - 1] == '\r' || (*p)[*len - 1] == '\n')) {
    (*len)--;
  }
}

/* Lightweight HTML escaper: intentionally escapes only the 5 HTML-special chars
 * (unlike fio_bstr_write_html_escape, which also encodes '+', '=', '!', '(', etc.). */
char *blog_bstr_append_html_escaped(char *out, const char *s, size_t len) {
  if (!s || !len)
    return out;
  size_t start = 0;
  for (size_t i = 0; i < len; ++i) {
    const char *rep = NULL;
    size_t rlen = 0;
    switch (s[i]) {
    case '&': rep = "&amp;"; rlen = 5; break;
    case '<': rep = "&lt;"; rlen = 4; break;
    case '>': rep = "&gt;"; rlen = 4; break;
    case '"': rep = "&quot;"; rlen = 6; break;
    case '\'': rep = "&#39;"; rlen = 5; break;
    default: break;
    }
    if (rep) {
      if (i > start)
        out = fio_bstr_write(out, s + start, i - start);
      out = fio_bstr_write(out, rep, rlen);
      start = i + 1;
    }
  }
  if (len > start)
    out = fio_bstr_write(out, s + start, len - start);
  return out;
}

char *blog_bstr_append_html_esc_cstr(char *out, const char *s) {
  if (!s)
    return out;
  return blog_bstr_append_html_escaped(out, s, strlen(s));
}

int blog_is_http_url(const char *url, size_t len) {
  if (!url)
    return 0;
  return (len > 8 && memcmp(url, "https://", 8) == 0) ||
         (len > 7 && memcmp(url, "http://", 7) == 0);
}

int blog_is_safe_url(const char *url, size_t len) {
  if (!url || len == 0 || len >= 512)
    return 0;
  if (url[0] == '/' && (len == 1 || url[1] != '/'))
    return 1;
  return blog_is_http_url(url, len);
}

int blog_extract_attr(const char *attrs,
                      size_t attrs_len,
                      const char *key,
                      const char **val_out,
                      size_t *val_len_out) {
  size_t klen = strlen(key);
  const char *p = attrs;
  const char *end = attrs + attrs_len;
  while (p < end) {
    while (p < end && (*p == ' ' || *p == '\t'))
      p++;
    const char *ks = p;
    while (p < end && (isalnum((unsigned char)*p) || *p == '_' || *p == '-'))
      p++;
    size_t cur_klen = (size_t)(p - ks);
    while (p < end && (*p == ' ' || *p == '\t'))
      p++;
    if (p >= end || *p != '=') {
      if (cur_klen == 0 && p < end)
        p++;
      continue;
    }
    p++;
    while (p < end && (*p == ' ' || *p == '\t'))
      p++;
    if (p >= end)
      break;
    const char *vs = NULL;
    size_t vlen = 0;
    if (*p == '"' || *p == '\'') {
      char q = *p++;
      vs = p;
      while (p < end && *p != q)
        p++;
      vlen = (size_t)(p - vs);
      if (p < end && *p == q)
        p++;
    } else {
      vs = p;
      while (p < end && *p != ' ' && *p != '\t')
        p++;
      vlen = (size_t)(p - vs);
    }
    if (cur_klen == klen && memcmp(ks, key, klen) == 0) {
      *val_out = vs;
      *val_len_out = vlen;
      return 1;
    }
  }
  return 0;
}

void blog_update_fence_state(const char *t,
                             size_t tlen,
                             size_t lead,
                             int *in_fence,
                             char *fence_char,
                             size_t *fence_len) {
  if (lead <= 3 && tlen >= 3 && (t[0] == '`' || t[0] == '~')) {
    char ch = t[0];
    size_t cnt = 0;
    while (cnt < tlen && t[cnt] == ch)
      cnt++;
    if (!*in_fence) {
      *in_fence = 1;
      *fence_char = ch;
      *fence_len = cnt;
    } else if (ch == *fence_char && cnt >= *fence_len) {
      int only_ws = 1;
      for (size_t k = cnt; k < tlen; ++k) {
        if (t[k] != ' ' && t[k] != '\t') {
          only_ws = 0;
          break;
        }
      }
      if (only_ws)
        *in_fence = 0;
    }
  }
}
