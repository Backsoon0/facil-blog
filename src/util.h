#ifndef FACIL_BLOG_UTIL_H
#define FACIL_BLOG_UTIL_H

#include "fio_runtime.h"

#include <stddef.h>
#include <string.h>

#define BSTR_LIT(b, lit) fio_bstr_write((b), (lit), sizeof(lit) - 1)
#define BSTR_CSTR(b, s)  fio_bstr_write((b), (s), strlen(s))

char *blog_xstrdup_n(const char *s, size_t n);
void blog_trim_span(const char **p, size_t *len);

char *blog_bstr_append_html_escaped(char *out, const char *s, size_t len);
char *blog_bstr_append_html_esc_cstr(char *out, const char *s);

int blog_is_http_url(const char *url, size_t len);
int blog_is_safe_url(const char *url, size_t len);

/* Extract key="value", key='value', or key=value from a directive/tag attribute block. */
int blog_extract_attr(const char *attrs,
                      size_t attrs_len,
                      const char *key,
                      const char **val_out,
                      size_t *val_len_out);

/* Track Markdown fenced code blocks (``` or ~~~). */
void blog_update_fence_state(const char *t,
                             size_t tlen,
                             size_t lead,
                             int *in_fence,
                             char *fence_char,
                             size_t *fence_len);

#endif /* FACIL_BLOG_UTIL_H */
