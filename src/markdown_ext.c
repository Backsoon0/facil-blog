#include "markdown_ext.h"
#include "fio_runtime.h"

#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define BSTR_LIT(b, lit) fio_bstr_write((b), (lit), sizeof(lit) - 1)

#define EXT_MAX_FOOTNOTES 64
#define EXT_MAX_TABS      16

static char *append_html_esc(char *out, const char *s, size_t len) {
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

static int extract_attr(const char *attrs,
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

static int has_bool_attr(const char *attrs, size_t attrs_len, const char *key) {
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
    if (p < end && *p == '=') {
      p++;
      while (p < end && (*p == ' ' || *p == '\t'))
        p++;
      if (p < end && (*p == '"' || *p == '\'')) {
        char q = *p++;
        while (p < end && *p != q)
          p++;
        if (p < end)
          p++;
      } else {
        while (p < end && *p != ' ' && *p != '\t')
          p++;
      }
      if (cur_klen == klen && memcmp(ks, key, klen) == 0)
        return 1;
    } else {
      if (cur_klen == klen && memcmp(ks, key, klen) == 0)
        return 1;
      if (cur_klen == 0 && p < end)
        p++;
    }
  }
  return 0;
}

static const char *find_substr_n(const char *hay, size_t hay_len, const char *needle) {
  size_t nlen = strlen(needle);
  if (nlen == 0 || nlen > hay_len)
    return NULL;
  for (size_t i = 0; i + nlen <= hay_len; ++i) {
    if (memcmp(hay + i, needle, nlen) == 0)
      return hay + i;
  }
  return NULL;
}

static void update_fence_state(const char *t,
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

/* *****************************************************************************
Markdown Footnotes ([^id] & [^id]: definition)
***************************************************************************** */

typedef struct ext_fn_s {
  char id[36];
  size_t id_len;
  char *body;    /* fio_bstr */
  int order;     /* 1-based display order once referenced, 0 if unreferenced */
  int ref_count;
} ext_fn_s;

static int is_valid_fn_id(const char *s, size_t len) {
  if (!s || len == 0 || len > 32)
    return 0;
  for (size_t i = 0; i < len; ++i) {
    unsigned char c = (unsigned char)s[i];
    if (!isalnum(c) && c != '-' && c != '_')
      return 0;
  }
  return 1;
}

static int find_fn_by_id(const ext_fn_s *fns, size_t count, const char *id, size_t len) {
  for (size_t i = 0; i < count; ++i) {
    if (fns[i].id_len == len && memcmp(fns[i].id, id, len) == 0)
      return (int)i;
  }
  return -1;
}

static int parse_fn_def_line(const char *t,
                             size_t tlen,
                             const char **out_id,
                             size_t *out_id_len,
                             const char **out_text,
                             size_t *out_text_len) {
  if (tlen < 5 || t[0] != '[' || t[1] != '^')
    return 0;
  const char *close = (const char *)memchr(t + 2, ']', tlen - 2);
  if (!close)
    return 0;
  size_t id_len = (size_t)(close - (t + 2));
  if (!is_valid_fn_id(t + 2, id_len))
    return 0;
  const char *after = close + 1;
  const char *tend = t + tlen;
  if (after >= tend || *after != ':')
    return 0;
  after++;
  while (after < tend && (*after == ' ' || *after == '\t'))
    after++;
  *out_id = t + 2;
  *out_id_len = id_len;
  *out_text = after;
  *out_text_len = (size_t)(tend - after);
  return 1;
}

static char *emit_line_with_footnotes(char *out,
                                      const char *line,
                                      size_t len,
                                      ext_fn_s *fns,
                                      size_t fn_count,
                                      int *next_order) {
  size_t i = 0;
  size_t chunk_start = 0;
  size_t code_ticks = 0;

  while (i < len) {
    if (line[i] == '`') {
      size_t ticks = 0;
      while (i + ticks < len && line[i + ticks] == '`')
        ticks++;
      if (code_ticks == 0)
        code_ticks = ticks;
      else if (ticks == code_ticks)
        code_ticks = 0;
      i += ticks;
      continue;
    }

    if (code_ticks == 0 && i + 3 < len && line[i] == '[' && line[i + 1] == '^') {
      if (i > 0 && line[i - 1] == '\\') {
        i += 2;
        continue;
      }
      const char *close = (const char *)memchr(line + i + 2, ']', len - (i + 2));
      if (close) {
        size_t id_len = (size_t)(close - (line + i + 2));
        size_t after_idx = (size_t)((close + 1) - line);
        int is_def_colon = (after_idx < len && line[after_idx] == ':');
        if (!is_def_colon && is_valid_fn_id(line + i + 2, id_len)) {
          int idx = find_fn_by_id(fns, fn_count, line + i + 2, id_len);
          if (idx >= 0) {
            if (i > chunk_start)
              out = fio_bstr_write(out, line + chunk_start, i - chunk_start);
            ext_fn_s *fn = &fns[idx];
            if (fn->order == 0) {
              (*next_order)++;
              fn->order = *next_order;
            }
            fn->ref_count++;
            char ref_html[160];
            int n;
            if (fn->ref_count == 1) {
              n = snprintf(ref_html,
                           sizeof(ref_html),
                           "<sup class=\"footnote-ref\" id=\"fnref-%d\">"
                           "<a href=\"#fn-%d\" data-footnote-ref=\"%d\">%d</a></sup>",
                           fn->order,
                           fn->order,
                           fn->order,
                           fn->order);
            } else {
              n = snprintf(ref_html,
                           sizeof(ref_html),
                           "<sup class=\"footnote-ref\" id=\"fnref-%d-%d\">"
                           "<a href=\"#fn-%d\" data-footnote-ref=\"%d\">%d</a></sup>",
                           fn->order,
                           fn->ref_count,
                           fn->order,
                           fn->order,
                           fn->order);
            }
            if (n > 0 && (size_t)n < sizeof(ref_html))
              out = fio_bstr_write(out, ref_html, (size_t)n);
            i = after_idx;
            chunk_start = i;
            continue;
          }
        }
      }
    }
    i++;
  }

  if (len > chunk_start)
    out = fio_bstr_write(out, line + chunk_start, len - chunk_start);
  return out;
}

/* *****************************************************************************
Static C Pre-rendering for <chiri-callout> and <chiri-tabs>
***************************************************************************** */

static char *emit_callout_html(char *out,
                               const char *attrs,
                               size_t attrs_len,
                               const char *inner,
                               size_t inner_len,
                               ext_fn_s *fns,
                               size_t fn_count,
                               int *next_fn_order) {
  const char *icon = "\xe2\x9c\xa6"; /* UTF-8 '✦' */
  size_t icon_len = 3;
  const char *v = NULL;
  size_t vlen = 0;
  if (extract_attr(attrs, attrs_len, "icon", &v, &vlen) && vlen > 0) {
    icon = v;
    icon_len = vlen;
  }
  const char *title = NULL;
  size_t title_len = 0;
  extract_attr(attrs, attrs_len, "title", &title, &title_len);
  int framed = has_bool_attr(attrs, attrs_len, "framed");

  out = BSTR_LIT(out, "\n<div class=\"chiri-callout-wrap\">");
  if (framed)
    out = BSTR_LIT(out, "<div class=\"chiri-frame\">");
  out = BSTR_LIT(out, "<div class=\"chiri-callout\"><span class=\"chiri-callout-icon\" aria-hidden=\"true\">");
  out = append_html_esc(out, icon, icon_len);
  out = BSTR_LIT(out, "</span><div class=\"chiri-callout-body\">");
  if (title && title_len > 0) {
    out = BSTR_LIT(out, "<div class=\"chiri-callout-title\">");
    out = append_html_esc(out, title, title_len);
    out = BSTR_LIT(out, "</div>");
  }
  out = BSTR_LIT(out, "<div class=\"chiri-callout-content\">\n\n");
  if (inner && inner_len > 0) {
    if (fn_count > 0) {
      const char *ip = inner;
      const char *iend = inner + inner_len;
      while (ip < iend) {
        const char *inl = (const char *)memchr(ip, '\n', (size_t)(iend - ip));
        const char *ilend = inl ? inl : iend;
        size_t ilen = (size_t)(ilend - ip);
        if (ilen > 0 && ip[ilen - 1] == '\r')
          ilen--;
        out = emit_line_with_footnotes(out, ip, ilen, fns, fn_count, next_fn_order);
        if (inl)
          out = BSTR_LIT(out, "\n");
        ip = inl ? (inl + 1) : iend;
      }
    } else {
      out = fio_bstr_write(out, inner, inner_len);
    }
  }
  out = BSTR_LIT(out, "\n\n</div></div></div>");
  if (framed)
    out = BSTR_LIT(out, "</div>");
  out = BSTR_LIT(out, "</div>\n\n");
  return out;
}

typedef struct ext_tab_s {
  char label[96];
  size_t label_len;
  int active;
  char *body; /* fio_bstr */
} ext_tab_s;

static int try_render_tabs_block(char **out_ptr,
                                 const char **p_ptr,
                                 const char *end,
                                 int tabs_group_id,
                                 ext_fn_s *fns,
                                 size_t fn_count,
                                 int *next_fn_order) {
  const char *p = *p_ptr;
  const char *first_nl = (const char *)memchr(p, '\n', (size_t)(end - p));
  const char *scan = first_nl ? (first_nl + 1) : end;

  ext_tab_s tabs[EXT_MAX_TABS];
  memset(tabs, 0, sizeof(tabs));
  size_t tab_count = 0;
  int in_tab = 0;
  int in_fence = 0;
  char fence_char = 0;
  size_t fence_len = 0;
  int found_close = 0;
  const char *after_close = scan;

  while (scan < end) {
    const char *nl = (const char *)memchr(scan, '\n', (size_t)(end - scan));
    const char *line_end = nl ? nl : end;
    size_t raw_len = (size_t)(line_end - scan);
    size_t trimmed_end = raw_len;
    if (trimmed_end > 0 && scan[trimmed_end - 1] == '\r')
      trimmed_end--;
    size_t lead = 0;
    while (lead < trimmed_end && scan[lead] == ' ')
      lead++;
    const char *t = scan + lead;
    size_t tlen = trimmed_end - lead;

    update_fence_state(t, tlen, lead, &in_fence, &fence_char, &fence_len);

    if (!in_fence) {
      if (tlen >= 13 && memcmp(t, "</chiri-tabs>", 13) == 0) {
        found_close = 1;
        after_close = nl ? (nl + 1) : end;
        break;
      }
      if (!in_tab && tlen >= 11 && memcmp(t, "<chiri-tab", 10) == 0 &&
          (t[10] == '>' || t[10] == ' ' || t[10] == '\t')) {
        const char *gt = (const char *)memchr(t + 10, '>', tlen - 10);
        if (gt && tab_count < EXT_MAX_TABS) {
          ext_tab_s *tb = &tabs[tab_count];
          const char *attrs = t + 10;
          size_t attrs_len = (size_t)(gt - attrs);
          const char *lbl = NULL;
          size_t lbl_len = 0;
          if (extract_attr(attrs, attrs_len, "label", &lbl, &lbl_len) && lbl_len > 0) {
            if (lbl_len >= sizeof(tb->label))
              lbl_len = sizeof(tb->label) - 1;
            memcpy(tb->label, lbl, lbl_len);
            tb->label[lbl_len] = '\0';
            tb->label_len = lbl_len;
          } else {
            int ln = snprintf(tb->label, sizeof(tb->label), "Tab %zu", tab_count + 1);
            tb->label_len = (ln > 0 && (size_t)ln < sizeof(tb->label)) ? (size_t)ln : 0;
          }
          tb->active = has_bool_attr(attrs, attrs_len, "active");

          const char *after_gt = gt + 1;
          size_t rem_len = (size_t)((t + tlen) - after_gt);
          const char *close_inline = find_substr_n(after_gt, rem_len, "</chiri-tab>");
          if (close_inline) {
            tb->body = fio_bstr_write(NULL, after_gt, (size_t)(close_inline - after_gt));
            tab_count++;
          } else {
            if (rem_len > 0) {
              tb->body = fio_bstr_write(NULL, after_gt, rem_len);
              tb->body = BSTR_LIT(tb->body, "\n");
            }
            in_tab = 1;
          }
          scan = nl ? (nl + 1) : end;
          continue;
        }
      }
      if (in_tab && tlen >= 12 && memcmp(t, "</chiri-tab>", 12) == 0) {
        in_tab = 0;
        tab_count++;
        scan = nl ? (nl + 1) : end;
        continue;
      }
    }

    if (in_tab && tab_count < EXT_MAX_TABS) {
      if (!in_fence && fn_count > 0) {
        tabs[tab_count].body = emit_line_with_footnotes(
            tabs[tab_count].body, scan, trimmed_end, fns, fn_count, next_fn_order);
      } else {
        tabs[tab_count].body = fio_bstr_write(tabs[tab_count].body, scan, raw_len);
      }
      if (nl)
        tabs[tab_count].body = BSTR_LIT(tabs[tab_count].body, "\n");
    }

    scan = nl ? (nl + 1) : end;
  }

  if (!found_close || tab_count == 0) {
    for (size_t i = 0; i < EXT_MAX_TABS; ++i) {
      if (tabs[i].body)
        fio_bstr_free(tabs[i].body);
    }
    return 0;
  }

  size_t active_idx = 0;
  for (size_t i = 0; i < tab_count; ++i) {
    if (tabs[i].active) {
      active_idx = i;
      break;
    }
  }

  char *out = *out_ptr;
  out = BSTR_LIT(out, "\n<div class=\"chiri-tabs-box\" data-chiri-tabs>\n"
                      "<div class=\"chiri-tabs-bar\" role=\"tablist\">\n");
  for (size_t i = 0; i < tab_count; ++i) {
    int on = (i == active_idx);
    char btn_open[192];
    int n = snprintf(btn_open,
                     sizeof(btn_open),
                     "<button type=\"button\" class=\"chiri-tab-btn\" "
                     "id=\"chiri-tabs-%d-t%zu\" role=\"tab\" "
                     "aria-controls=\"chiri-tabs-%d-p%zu\" "
                     "aria-selected=\"%s\" tabindex=\"%d\">",
                     tabs_group_id,
                     i,
                     tabs_group_id,
                     i,
                     on ? "true" : "false",
                     on ? 0 : -1);
    if (n > 0 && (size_t)n < sizeof(btn_open))
      out = fio_bstr_write(out, btn_open, (size_t)n);
    out = append_html_esc(out, tabs[i].label, tabs[i].label_len);
    out = BSTR_LIT(out, "</button>\n");
  }
  out = BSTR_LIT(out, "</div>\n<div class=\"chiri-tabs-panels\">\n");
  for (size_t i = 0; i < tab_count; ++i) {
    int on = (i == active_idx);
    char panel_open[192];
    int n = snprintf(panel_open,
                     sizeof(panel_open),
                     "<div class=\"chiri-tab-panel\" id=\"chiri-tabs-%d-p%zu\" "
                     "role=\"tabpanel\" aria-labelledby=\"chiri-tabs-%d-t%zu\"%s>\n\n",
                     tabs_group_id,
                     i,
                     tabs_group_id,
                     i,
                     on ? "" : " hidden");
    if (n > 0 && (size_t)n < sizeof(panel_open))
      out = fio_bstr_write(out, panel_open, (size_t)n);
    if (tabs[i].body && fio_bstr_len(tabs[i].body) > 0)
      out = fio_bstr_write(out, tabs[i].body, fio_bstr_len(tabs[i].body));
    out = BSTR_LIT(out, "\n\n</div>\n");
  }
  out = BSTR_LIT(out, "</div>\n</div>\n\n");

  for (size_t i = 0; i < EXT_MAX_TABS; ++i) {
    if (tabs[i].body)
      fio_bstr_free(tabs[i].body);
  }

  *out_ptr = out;
  *p_ptr = after_close;
  return 1;
}

/* *****************************************************************************
Public Entry Point
***************************************************************************** */

char *markdown_ext_preprocess(const char *md, size_t md_len) {
  ext_fn_s fns[EXT_MAX_FOOTNOTES];
  memset(fns, 0, sizeof(fns));
  size_t fn_count = 0;

  /* Pass 1: Collect [^id]: definitions outside fenced code blocks */
  {
    const char *p = md;
    const char *end = md + md_len;
    int in_fence = 0;
    char fence_char = 0;
    size_t fence_len = 0;
    int active_fn = -1;

    while (p < end) {
      const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
      const char *line_end = nl ? nl : end;
      size_t raw_line_len = (size_t)(line_end - p);
      size_t trimmed_end = raw_line_len;
      if (trimmed_end > 0 && p[trimmed_end - 1] == '\r')
        trimmed_end--;

      size_t lead = 0;
      while (lead < trimmed_end && p[lead] == ' ')
        lead++;
      const char *t = p + lead;
      size_t tlen = trimmed_end - lead;

      update_fence_state(t, tlen, lead, &in_fence, &fence_char, &fence_len);

      if (!in_fence) {
        const char *id = NULL;
        size_t id_len = 0;
        const char *text = NULL;
        size_t text_len = 0;
        if (lead <= 3 && parse_fn_def_line(t, tlen, &id, &id_len, &text, &text_len)) {
          int existing = find_fn_by_id(fns, fn_count, id, id_len);
          if (existing >= 0) {
            fio_bstr_free(fns[existing].body);
            fns[existing].body = fio_bstr_write(NULL, text, text_len);
            active_fn = existing;
          } else if (fn_count < EXT_MAX_FOOTNOTES) {
            ext_fn_s *fn = &fns[fn_count];
            memcpy(fn->id, id, id_len);
            fn->id[id_len] = '\0';
            fn->id_len = id_len;
            fn->body = fio_bstr_write(NULL, text, text_len);
            active_fn = (int)fn_count;
            fn_count++;
          } else {
            active_fn = -1;
          }
        } else if (active_fn >= 0 &&
                   ((lead >= 2 && tlen > 0) ||
                    (trimmed_end > 0 && p[0] == '\t'))) {
          const char *cont = (p[0] == '\t') ? (p + 1) : (p + lead);
          size_t cont_len = (size_t)((p + trimmed_end) - cont);
          while (cont_len > 0 && (*cont == ' ' || *cont == '\t')) {
            cont++;
            cont_len--;
          }
          if (cont_len > 0) {
            if (fns[active_fn].body && fio_bstr_len(fns[active_fn].body) > 0)
              fns[active_fn].body = BSTR_LIT(fns[active_fn].body, " ");
            fns[active_fn].body = fio_bstr_write(fns[active_fn].body, cont, cont_len);
          }
        } else {
          active_fn = -1;
        }
      } else {
        active_fn = -1;
      }

      p = nl ? (nl + 1) : end;
    }
  }

  /* Pass 2: Expand <chiri-callout>, <chiri-tabs>, strip footnote defs, rewrite [^id] */
  char *out = NULL;
  const char *p = md;
  const char *end = md + md_len;

  int in_fence = 0;
  char fence_char = 0;
  size_t fence_len = 0;
  int skipping_fn_def = 0;
  int next_fn_order = 0;
  int tabs_group_id = 0;

  while (p < end) {
    const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
    const char *line_end = nl ? nl : end;
    size_t raw_line_len = (size_t)(line_end - p);
    size_t trimmed_end = raw_line_len;
    if (trimmed_end > 0 && p[trimmed_end - 1] == '\r')
      trimmed_end--;

    size_t lead = 0;
    while (lead < trimmed_end && p[lead] == ' ')
      lead++;
    const char *t = p + lead;
    size_t tlen = trimmed_end - lead;

    update_fence_state(t, tlen, lead, &in_fence, &fence_char, &fence_len);

    if (!in_fence && fn_count > 0) {
      const char *id = NULL;
      size_t id_len = 0;
      const char *text = NULL;
      size_t text_len = 0;
      if (lead <= 3 && parse_fn_def_line(t, tlen, &id, &id_len, &text, &text_len)) {
        skipping_fn_def = 1;
        p = nl ? (nl + 1) : end;
        continue;
      }
      if (skipping_fn_def &&
          ((lead >= 2 && tlen > 0) || (trimmed_end > 0 && p[0] == '\t'))) {
        p = nl ? (nl + 1) : end;
        continue;
      }
      skipping_fn_def = 0;
    } else {
      skipping_fn_def = 0;
    }

    if (!in_fence && tlen >= 15 && memcmp(t, "<chiri-callout", 14) == 0 &&
        (t[14] == '>' || t[14] == ' ' || t[14] == '\t')) {
      const char *gt = (const char *)memchr(t + 14, '>', tlen - 14);
      if (gt) {
        const char *attrs = t + 14;
        size_t attrs_len = (size_t)(gt - attrs);
        const char *after_gt = gt + 1;
        size_t rem_len = (size_t)((t + tlen) - after_gt);
        const char *close_inline = find_substr_n(after_gt, rem_len, "</chiri-callout>");
        if (close_inline) {
          out = emit_callout_html(out,
                                  attrs,
                                  attrs_len,
                                  after_gt,
                                  (size_t)(close_inline - after_gt),
                                  fns,
                                  fn_count,
                                  &next_fn_order);
          p = nl ? (nl + 1) : end;
          continue;
        }
        const char *scan = nl ? (nl + 1) : end;
        const char *body_start = scan;
        const char *body_end = NULL;
        const char *after_close = scan;
        int c_fence = 0;
        char c_fchar = 0;
        size_t c_flen = 0;
        while (scan < end) {
          const char *cnl = (const char *)memchr(scan, '\n', (size_t)(end - scan));
          const char *clend = cnl ? cnl : end;
          size_t clen = (size_t)(clend - scan);
          if (clen > 0 && scan[clen - 1] == '\r')
            clen--;
          size_t clead = 0;
          while (clead < clen && scan[clead] == ' ')
            clead++;
          update_fence_state(scan + clead, clen - clead, clead, &c_fence, &c_fchar, &c_flen);
          if (!c_fence && clen - clead >= 16 &&
              memcmp(scan + clead, "</chiri-callout>", 16) == 0) {
            body_end = scan;
            after_close = cnl ? (cnl + 1) : end;
            break;
          }
          scan = cnl ? (cnl + 1) : end;
        }
        if (body_end) {
          out = emit_callout_html(out,
                                  attrs,
                                  attrs_len,
                                  body_start,
                                  (size_t)(body_end - body_start),
                                  fns,
                                  fn_count,
                                  &next_fn_order);
          p = after_close;
          continue;
        }
      }
    }

    if (!in_fence && tlen >= 12 && memcmp(t, "<chiri-tabs", 11) == 0 &&
        (t[11] == '>' || t[11] == ' ' || t[11] == '\t')) {
      tabs_group_id++;
      if (try_render_tabs_block(&out, &p, end, tabs_group_id, fns, fn_count, &next_fn_order)) {
        continue;
      }
      tabs_group_id--;
    }

    if (!in_fence && fn_count > 0) {
      out = emit_line_with_footnotes(out, p, trimmed_end, fns, fn_count, &next_fn_order);
    } else {
      out = fio_bstr_write(out, p, raw_line_len);
    }
    if (nl)
      out = BSTR_LIT(out, "\n");

    p = nl ? (nl + 1) : end;
  }

  if (next_fn_order > 0) {
    out = BSTR_LIT(out, "\n\n<section class=\"footnotes\" data-footnotes>\n<ol>\n");
    for (int ord = 1; ord <= next_fn_order; ++ord) {
      for (size_t k = 0; k < fn_count; ++k) {
        if (fns[k].order != ord)
          continue;
        char li_open[64];
        int n = snprintf(li_open, sizeof(li_open), "<li id=\"fn-%d\">\n\n", ord);
        if (n > 0 && (size_t)n < sizeof(li_open))
          out = fio_bstr_write(out, li_open, (size_t)n);
        if (fns[k].body && fio_bstr_len(fns[k].body) > 0) {
          out = fio_bstr_write(out, fns[k].body, fio_bstr_len(fns[k].body));
          out = BSTR_LIT(out, " ");
        }
        char back_html[128];
        n = snprintf(back_html,
                     sizeof(back_html),
                     "<a href=\"#fnref-%d\" class=\"footnote-backref\" "
                     "data-footnote-backref=\"%d\" aria-label=\"Back to content\">&#8617;</a>\n\n</li>\n",
                     ord,
                     ord);
        if (n > 0 && (size_t)n < sizeof(back_html))
          out = fio_bstr_write(out, back_html, (size_t)n);
        break;
      }
    }
    out = BSTR_LIT(out, "</ol>\n</section>\n");
  }

  for (size_t k = 0; k < fn_count; ++k) {
    if (fns[k].body)
      fio_bstr_free(fns[k].body);
  }

  if (!out)
    out = fio_bstr_write(NULL, "", 0);
  return out;
}
