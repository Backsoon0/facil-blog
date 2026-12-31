#include "embed.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BSTR_LIT(b, lit) fio_bstr_write((b), (lit), sizeof(lit) - 1)
#define BSTR_CSTR(b, s)  fio_bstr_write((b), (s), strlen(s))

/* *****************************************************************************
HTML / Attribute Escaping & Validation Helpers
***************************************************************************** */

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

static int is_http_url(const char *url, size_t len) {
  if (!url)
    return 0;
  if (len > 8 && strncmp(url, "https://", 8) == 0)
    return 1;
  if (len > 7 && strncmp(url, "http://", 7) == 0)
    return 1;
  return 0;
}

/* Extract lowercase host (without leading "www.") and path start pointer */
static int parse_url_host_path(const char *url,
                               size_t len,
                               char *host_out,
                               size_t host_cap,
                               const char **path_out,
                               size_t *path_len_out) {
  if (!is_http_url(url, len))
    return 0;
  const char *p = url + (url[4] == 's' ? 8 : 7);
  const char *end = url + len;
  const char *host_start = p;
  while (p < end && *p != '/' && *p != '?' && *p != '#' && *p != ':')
    p++;
  size_t hlen = (size_t)(p - host_start);
  if (hlen == 0 || hlen >= host_cap)
    return 0;

  /* Lowercase host */
  char tmp[256];
  if (hlen >= sizeof(tmp))
    return 0;
  for (size_t i = 0; i < hlen; ++i)
    tmp[i] = (char)tolower((unsigned char)host_start[i]);
  tmp[hlen] = '\0';

  const char *clean_host = tmp;
  if (hlen > 4 && strncmp(tmp, "www.", 4) == 0) {
    clean_host += 4;
    hlen -= 4;
  }
  memcpy(host_out, clean_host, hlen + 1);

  /* Skip optional port */
  while (p < end && *p != '/' && *p != '?' && *p != '#')
    p++;

  const char *path_start = p;
  const char *path_end = p;
  while (path_end < end && *path_end != '?' && *path_end != '#')
    path_end++;

  *path_out = path_start;
  *path_len_out = (size_t)(path_end - path_start);
  return 1;
}

/* Extract key="value" or key='value' from directive attribute block */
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
    if (p >= end || *p != '=')
      break;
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

/* *****************************************************************************
Directive Renderers
***************************************************************************** */

static const char LINK_ICON_SVG[] =
    "<svg xmlns=\"http://www.w3.org/2000/svg\" viewBox=\"0 0 16 16\" width=\"16\" height=\"16\" fill=\"currentColor\" aria-hidden=\"true\">"
    "<path d=\"m7.775 3.275 1.25-1.25a3.5 3.5 0 1 1 4.95 4.95l-2.5 2.5a3.5 3.5 0 0 1-4.95 0 .751.751 0 0 1 .018-1.042.751.751 0 0 1 1.042-.018 1.998 1.998 0 0 0 2.83 0l2.5-2.5a2.002 2.002 0 0 0-2.83-2.83l-1.25 1.25a.751.751 0 0 1-1.042-.018.751.751 0 0 1-.018-1.042Zm-4.69 9.64a1.998 1.998 0 0 0 2.83 0l1.25-1.25a.751.751 0 0 1 1.042.018.751.751 0 0 1 .018 1.042l-1.25 1.25a3.5 3.5 0 1 1-4.95-4.95l2.5-2.5a3.5 3.5 0 0 1 4.95 0 .751.751 0 0 1-.018 1.042.751.751 0 0 1-1.042.018 1.998 1.998 0 0 0-2.83 0l-2.5 2.5a1.998 1.998 0 0 0 0 2.83Z\"></path>"
    "</svg>";

static FIOBJ lookup_link_meta(FIOBJ link_meta, const char *url, size_t url_len) {
  if (!FIOBJ_TYPE_IS(link_meta, FIOBJ_T_HASH))
    return FIOBJ_INVALID;
  FIOBJ entry = fiobj_hash_get2(link_meta, url, url_len);
  if (FIOBJ_TYPE_IS(entry, FIOBJ_T_HASH))
    return entry;
  return FIOBJ_INVALID;
}

static fio_str_info_s meta_field_str(FIOBJ entry, const char *field) {
  fio_str_info_s empty = {0};
  if (!FIOBJ_TYPE_IS(entry, FIOBJ_T_HASH))
    return empty;
  FIOBJ v = fiobj_hash_get2(entry, field, strlen(field));
  if (FIOBJ_TYPE_IS(v, FIOBJ_T_STRING))
    return fiobj2cstr(v);
  return empty;
}

static char *render_link_directive(char *out,
                                   const char *attrs,
                                   size_t attrs_len,
                                   FIOBJ link_meta,
                                   int enable_link_card) {
  const char *url = NULL;
  size_t url_len = 0;
  if (!extract_attr(attrs, attrs_len, "url", &url, &url_len))
    return NULL;

  char host[256];
  const char *path = NULL;
  size_t path_len = 0;
  if (!parse_url_host_path(url, url_len, host, sizeof(host), &path, &path_len))
    return NULL;

  if (!enable_link_card) {
    out = BSTR_LIT(out, "<p><a href=\"");
    out = append_html_esc(out, url, url_len);
    out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"noopener noreferrer\">");
    out = append_html_esc(out, url, url_len);
    out = BSTR_LIT(out, "</a></p>\n");
    return out;
  }

  /* Inline overrides take precedence over content/link-cards.json */
  const char *title = NULL, *desc = NULL, *image = NULL, *site_name = NULL;
  size_t title_len = 0, desc_len = 0, image_len = 0, site_len = 0;

  FIOBJ entry = lookup_link_meta(link_meta, url, url_len);
  if (FIOBJ_TYPE_IS(entry, FIOBJ_T_HASH)) {
    fio_str_info_s s;
    s = meta_field_str(entry, "title");
    if (s.buf && s.len) { title = s.buf; title_len = s.len; }
    s = meta_field_str(entry, "description");
    if (s.buf && s.len) { desc = s.buf; desc_len = s.len; }
    s = meta_field_str(entry, "image");
    if (s.buf && s.len) { image = s.buf; image_len = s.len; }
    s = meta_field_str(entry, "siteName");
    if (s.buf && s.len) { site_name = s.buf; site_len = s.len; }
  }

  extract_attr(attrs, attrs_len, "title", &title, &title_len);
  extract_attr(attrs, attrs_len, "description", &desc, &desc_len);
  extract_attr(attrs, attrs_len, "image", &image, &image_len);
  extract_attr(attrs, attrs_len, "siteName", &site_name, &site_len);

  /* Allow relative local images (/images/..., rejecting protocol-relative //...) or http(s):// */
  int is_local_img = (image && image_len > 0 && image[0] == '/' &&
                      (image_len == 1 || image[1] != '/'));
  int has_image = is_local_img || (image && image_len > 0 && is_http_url(image, image_len));
  const char *domain = (site_name && site_len > 0) ? site_name : host;
  size_t domain_len = (site_name && site_len > 0) ? site_len : strlen(host);

  out = BSTR_LIT(out, "\n<div class=\"link-card-wrapper\"><a href=\"");
  out = append_html_esc(out, url, url_len);
  out = BSTR_LIT(out, "\" class=\"link-card ");
  out = BSTR_CSTR(out, has_image ? "has-image" : "no-image");
  out = BSTR_LIT(out, "\" target=\"_blank\" rel=\"noopener noreferrer\">");

  out = BSTR_LIT(out, "<div class=\"link-card-content\">");
  out = BSTR_LIT(out, "<div class=\"link-card-url\">");
  out = BSTR_LIT(out, LINK_ICON_SVG);
  out = BSTR_LIT(out, "<span>");
  out = append_html_esc(out, domain, domain_len);
  out = BSTR_LIT(out, "</span></div>");

  if (title && title_len > 0) {
    out = BSTR_LIT(out, "<div class=\"link-card-title\">");
    out = append_html_esc(out, title, title_len);
    out = BSTR_LIT(out, "</div>");
  }
  if (desc && desc_len > 0) {
    out = BSTR_LIT(out, "<div class=\"link-card-description\">");
    out = append_html_esc(out, desc, desc_len);
    out = BSTR_LIT(out, "</div>");
  }
  out = BSTR_LIT(out, "</div>");

  if (has_image) {
    out = BSTR_LIT(out, "<div class=\"link-card-image-outer\"><div class=\"link-card-image\"><img src=\"");
    out = append_html_esc(out, image, image_len);
    out = BSTR_LIT(out, "\" alt=\"");
    if (title && title_len > 0)
      out = append_html_esc(out, title, title_len);
    out = BSTR_LIT(out, "\" loading=\"lazy\" decoding=\"async\" /></div></div>");
  }

  out = BSTR_LIT(out, "</a></div>\n\n");
  return out;
}

static char *render_spotify_directive(char *out, const char *attrs, size_t attrs_len) {
  const char *url = NULL;
  size_t url_len = 0;
  if (!extract_attr(attrs, attrs_len, "url", &url, &url_len))
    return NULL;

  char host[256];
  const char *path = NULL;
  size_t path_len = 0;
  if (!parse_url_host_path(url, url_len, host, sizeof(host), &path, &path_len))
    return NULL;
  if (strcmp(host, "open.spotify.com") != 0)
    return NULL;

  /* Strip optional leading /embed */
  if (path_len > 6 && strncmp(path, "/embed/", 7) == 0) {
    path += 6;
    path_len -= 6;
  }

  /* Validate /(track|album|artist|episode|playlist|show)/<alnum> */
  const char *types[] = {"/track/", "/album/", "/artist/", "/episode/", "/playlist/", "/show/"};
  int matched_type = -1;
  size_t prefix_len = 0;
  for (int i = 0; i < 6; ++i) {
    size_t tl = strlen(types[i]);
    if (path_len > tl && strncmp(path, types[i], tl) == 0) {
      matched_type = i;
      prefix_len = tl;
      break;
    }
  }
  if (matched_type < 0)
    return NULL;

  const char *id = path + prefix_len;
  size_t id_len = path_len - prefix_len;
  while (id_len > 0 && id[id_len - 1] == '/')
    id_len--;
  if (id_len == 0 || id_len > 64)
    return NULL;
  for (size_t i = 0; i < id_len; ++i) {
    if (!isalnum((unsigned char)id[i]))
      return NULL;
  }

  const char *height = (matched_type == 0 || matched_type == 3) ? "152" : "352";

  out = BSTR_LIT(out, "\n<figure class=\"embed-frame\"><iframe style=\"border-radius:12px\" src=\"https://open.spotify.com/embed");
  out = fio_bstr_write(out, path, prefix_len);
  out = fio_bstr_write(out, id, id_len);
  out = BSTR_LIT(out, "?utm_source=generator\" width=\"100%\" height=\"");
  out = BSTR_CSTR(out, height);
  out = BSTR_LIT(out, "\" frameborder=\"0\" allowfullscreen=\"\" allow=\"autoplay; clipboard-write; encrypted-media; fullscreen; picture-in-picture\" loading=\"lazy\"></iframe></figure>\n\n");
  return out;
}

static int is_valid_yt_id(const char *s, size_t n) {
  if (n != 11)
    return 0;
  for (size_t i = 0; i < n; ++i) {
    unsigned char c = (unsigned char)s[i];
    if (!isalnum(c) && c != '_' && c != '-')
      return 0;
  }
  return 1;
}

static char *render_youtube_directive(char *out, const char *attrs, size_t attrs_len) {
  const char *vid = NULL;
  size_t vid_len = 0;

  if (extract_attr(attrs, attrs_len, "id", &vid, &vid_len) && is_valid_yt_id(vid, vid_len)) {
    /* ok */
  } else {
    vid = NULL;
    vid_len = 0;
    const char *url = NULL;
    size_t url_len = 0;
    if (!extract_attr(attrs, attrs_len, "url", &url, &url_len))
      return NULL;
    char host[256];
    const char *path = NULL;
    size_t path_len = 0;
    if (!parse_url_host_path(url, url_len, host, sizeof(host), &path, &path_len))
      return NULL;

    if (strcmp(host, "youtu.be") == 0) {
      if (path_len > 1 && path[0] == '/') {
        const char *s = path + 1;
        size_t sl = path_len - 1;
        const char *slash = (const char *)memchr(s, '/', sl);
        if (slash) sl = (size_t)(slash - s);
        if (is_valid_yt_id(s, sl)) { vid = s; vid_len = sl; }
      }
    } else if (strcmp(host, "youtube.com") == 0 || strcmp(host, "m.youtube.com") == 0) {
      if (path_len > 7 && strncmp(path, "/embed/", 7) == 0) {
        const char *s = path + 7;
        size_t sl = path_len - 7;
        const char *slash = (const char *)memchr(s, '/', sl);
        if (slash) sl = (size_t)(slash - s);
        if (is_valid_yt_id(s, sl)) { vid = s; vid_len = sl; }
      } else {
        /* Look for ?v=... or &v=... */
        const char *q = (const char *)memchr(url, '?', url_len);
        if (q) {
          const char *p = q + 1;
          const char *end = url + url_len;
          while (p < end) {
            const char *amp = (const char *)memchr(p, '&', (size_t)(end - p));
            const char *se = amp ? amp : end;
            if (se - p > 2 && p[0] == 'v' && p[1] == '=') {
              if (is_valid_yt_id(p + 2, (size_t)(se - (p + 2)))) {
                vid = p + 2;
                vid_len = (size_t)(se - (p + 2));
                break;
              }
            }
            if (!amp) break;
            p = amp + 1;
          }
        }
      }
    }
  }

  if (!vid || !vid_len)
    return NULL;

  out = BSTR_LIT(out, "\n<figure class=\"embed-frame\"><iframe style=\"border-radius:6px\" src=\"https://www.youtube.com/embed/");
  out = fio_bstr_write(out, vid, vid_len);
  out = BSTR_LIT(out, "\" title=\"YouTube video player\" loading=\"lazy\" frameborder=\"0\" allow=\"accelerometer; autoplay; clipboard-write; encrypted-media; gyroscope; picture-in-picture\" allowfullscreen></iframe></figure>\n\n");
  return out;
}

static int is_valid_bvid(const char *s, size_t n) {
  if (n < 4 || n > 24 || s[0] != 'B' || s[1] != 'V')
    return 0;
  for (size_t i = 2; i < n; ++i) {
    if (!isalnum((unsigned char)s[i]))
      return 0;
  }
  return 1;
}

static char *render_bilibili_directive(char *out, const char *attrs, size_t attrs_len) {
  const char *bvid = NULL;
  size_t bvid_len = 0;

  if (extract_attr(attrs, attrs_len, "id", &bvid, &bvid_len) && is_valid_bvid(bvid, bvid_len)) {
    /* ok */
  } else {
    bvid = NULL;
    bvid_len = 0;
    const char *url = NULL;
    size_t url_len = 0;
    if (!extract_attr(attrs, attrs_len, "url", &url, &url_len))
      return NULL;
    char host[256];
    const char *path = NULL;
    size_t path_len = 0;
    if (!parse_url_host_path(url, url_len, host, sizeof(host), &path, &path_len))
      return NULL;
    if (strcmp(host, "bilibili.com") != 0 && strcmp(host, "m.bilibili.com") != 0)
      return NULL;

    /* Find /video/BV... */
    const char *vpos = NULL;
    for (size_t i = 0; i + 9 <= path_len; ++i) {
      if (memcmp(path + i, "/video/BV", 9) == 0) {
        vpos = path + i + 7;
        break;
      }
    }
    if (vpos) {
      const char *p = vpos;
      const char *pe = path + path_len;
      while (p < pe && isalnum((unsigned char)*p))
        p++;
      if (is_valid_bvid(vpos, (size_t)(p - vpos))) {
        bvid = vpos;
        bvid_len = (size_t)(p - vpos);
      }
    }
  }

  if (!bvid || !bvid_len)
    return NULL;

  out = BSTR_LIT(out, "\n<figure class=\"embed-frame\"><iframe style=\"border-radius:6px\" src=\"https://player.bilibili.com/player.html?isOutside=true&amp;bvid=");
  out = fio_bstr_write(out, bvid, bvid_len);
  out = BSTR_LIT(out, "&amp;p=1&amp;autoplay=0&amp;muted=0\" title=\"Bilibili video player\" loading=\"lazy\" scrolling=\"no\" frameborder=\"0\" allowfullscreen=\"true\"></iframe></figure>\n\n");
  return out;
}

static char *render_github_directive(char *out, const char *attrs, size_t attrs_len) {
  const char *repo = NULL;
  size_t repo_len = 0;
  if (!extract_attr(attrs, attrs_len, "repo", &repo, &repo_len))
    return NULL;

  const char *slash = (const char *)memchr(repo, '/', repo_len);
  if (!slash || slash == repo || slash == repo + repo_len - 1)
    return NULL;

  const char *owner = repo;
  size_t owner_len = (size_t)(slash - repo);
  const char *name = slash + 1;
  size_t name_len = (size_t)((repo + repo_len) - name);

  if (owner_len > 64 || name_len > 128)
    return NULL;
  for (size_t i = 0; i < owner_len; ++i) {
    unsigned char c = (unsigned char)owner[i];
    if (!isalnum(c) && c != '-')
      return NULL;
  }
  for (size_t i = 0; i < name_len; ++i) {
    unsigned char c = (unsigned char)name[i];
    if (!isalnum(c) && c != '.' && c != '_' && c != '-')
      return NULL;
  }

  out = BSTR_LIT(out, "\n<div class=\"gc-wrapper\"><a href=\"https://github.com/");
  out = fio_bstr_write(out, repo, repo_len);
  out = BSTR_LIT(out, "\" class=\"gc-container\" target=\"_blank\" rel=\"noopener noreferrer\" data-repo=\"");
  out = fio_bstr_write(out, repo, repo_len);
  out = BSTR_LIT(out, "\"><div class=\"gc-title-bar\"><div class=\"gc-owner-avatar\" style=\"background-size: cover; background-position: center;\" aria-hidden=\"true\"></div><span class=\"gc-repo-title\"><span>");
  out = append_html_esc(out, owner, owner_len);
  out = BSTR_LIT(out, "<span class=\"gc-slash\" aria-hidden=\"true\">/</span><strong>");
  out = append_html_esc(out, name, name_len);
  out = BSTR_LIT(out, "</strong></span></span>"
                      "<svg class=\"gc-github-icon\" width=\"24\" height=\"24\" viewBox=\"0 0 24 24\" fill=\"currentColor\" aria-hidden=\"true\">"
                      "<path d=\"M12 1C5.9225 1 1 5.9225 1 12C1 16.8675 4.14875 20.9787 8.52125 22.4362C9.07125 22.5325 9.2775 22.2025 9.2775 21.9137C9.2775 21.6525 9.26375 20.7862 9.26375 19.865C6.5 20.3737 5.785 19.1912 5.565 18.5725C5.44125 18.2562 4.905 17.28 4.4375 17.0187C4.0525 16.8125 3.5025 16.3037 4.42375 16.29C5.29 16.2762 5.90875 17.0875 6.115 17.4175C7.105 19.0812 8.68625 18.6137 9.31875 18.325C9.415 17.61 9.70375 17.1287 10.02 16.8537C7.5725 16.5787 5.015 15.63 5.015 11.4225C5.015 10.2262 5.44125 9.23625 6.1425 8.46625C6.0325 8.19125 5.6475 7.06375 6.2525 5.55125C6.2525 5.55125 7.17375 5.2625 9.2775 6.67875C10.1575 6.43125 11.0925 6.3075 12.0275 6.3075C12.9625 6.3075 13.8975 6.43125 14.7775 6.67875C16.8813 5.24875 17.8025 5.55125 17.8025 5.55125C18.4075 7.06375 18.0225 8.19125 17.9125 8.46625C18.6138 9.23625 19.04 10.2125 19.04 11.4225C19.04 15.6437 16.4688 16.5787 14.0213 16.8537C14.42 17.1975 14.7638 17.8575 14.7638 18.8887C14.7638 20.36 14.75 21.5425 14.75 21.9137C14.75 22.2025 14.9563 22.5462 15.5063 22.4362C19.8513 20.9787 23 16.8537 23 12C23 5.9225 18.0775 1 12 1Z\"></path>"
                      "</svg></div>"
                      "<div class=\"gc-repo-description\">--</div>"
                      "<div class=\"gc-info-bar\">"
                      "<svg class=\"gc-info-icon\" height=\"16\" width=\"16\" viewBox=\"0 0 16 16\" fill=\"currentColor\" aria-hidden=\"true\"><path d=\"M8 .25a.75.75 0 0 1 .673.418l1.882 3.815 4.21.612a.75.75 0 0 1 .416 1.279l-3.046 2.97.719 4.192a.751.751 0 0 1-1.088.791L8 12.347l-3.766 1.98a.75.75 0 0 1-1.088-.79l.72-4.194L.818 6.374a.75.75 0 0 1 .416-1.28l4.21-.611L7.327.668A.75.75 0 0 1 8 .25Zm0 2.445L6.615 5.5a.75.75 0 0 1-.564.41l-3.097.45 2.24 2.184a.75.75 0 0 1 .216.664l-.528 3.084 2.769-1.456a.75.75 0 0 1 .698 0l2.77 1.456-.53-3.084a.75.75 0 0 1 .216-.664l2.24-2.183-3.096-.45a.75.75 0 0 1-.564-.41L8 2.694Z\"></path></svg>"
                      "<span class=\"gc-stars-count\" aria-label=\"Stars\">--</span>"
                      "<svg class=\"gc-info-icon\" height=\"16\" width=\"16\" viewBox=\"0 0 16 16\" fill=\"currentColor\" aria-hidden=\"true\"><path d=\"M5 5.372v.878c0 .414.336.75.75.75h4.5a.75.75 0 0 0 .75-.75v-.878a2.25 2.25 0 1 1 1.5 0v.878a2.25 2.25 0 0 1-2.25 2.25h-1.5v2.128a2.251 2.251 0 1 1-1.5 0V8.5h-1.5A2.25 2.25 0 0 1 3.5 6.25v-.878a2.25 2.25 0 1 1 1.5 0ZM5 3.25a.75.75 0 1 0-1.5 0 .75.75 0 0 0 1.5 0Zm6.75.75a.75.75 0 1 0 0-1.5.75.75 0 0 0 0 1.5Zm-3 8.75a.75.75 0 1 0-1.5 0 .75.75 0 0 0 1.5 0Z\"></path></svg>"
                      "<span class=\"gc-forks-count\" aria-label=\"Forks\">--</span>"
                      "<svg class=\"gc-info-icon\" height=\"16\" width=\"16\" viewBox=\"0 0 16 16\" fill=\"currentColor\" aria-hidden=\"true\"><path d=\"M8.75.75V2h.985c.304 0 .603.08.867.231l1.29.736c.038.022.08.033.124.033h2.234a.75.75 0 0 1 0 1.5h-.427l2.111 4.692a.75.75 0 0 1-.154.838l-.53-.53.529.531-.001.002-.002.002-.006.006-.006.005-.01.01-.045.04c-.21.176-.441.327-.686.45C14.556 10.78 13.88 11 13 11a4.498 4.498 0 0 1-2.023-.454 3.544 3.544 0 0 1-.686-.45l-.045-.04-.016-.015-.006-.006-.004-.004v-.001a.75.75 0 0 1-.154-.838L12.178 4.5h-.162c-.305 0-.604-.079-.868-.231l-1.29-.736a.245.245 0 0 0-.124-.033H8.75V13h2.5a.75.75 0 0 1 0 1.5h-6.5a.75.75 0 0 1 0-1.5h2.5V3.5h-.984a.245.245 0 0 0-.124.033l-1.289.737c-.265.15-.564.23-.869.23h-.162l2.112 4.692a.75.75 0 0 1-.154.838l-.53-.53.529.531-.001.002-.002.002-.006.006-.016.015-.045.04c-.21.176-.441.327-.686.45C4.556 10.78 3.88 11 3 11a4.498 4.498 0 0 1-2.023-.454 3.544 3.544 0 0 1-.686-.45l-.045-.04-.016-.015-.006-.006-.004-.004v-.001a.75.75 0 0 1-.154-.838L2.178 4.5H1.75a.75.75 0 0 1 0-1.5h2.234a.249.249 0 0 0 .125-.033l1.288-.737c.265-.15.564-.23.869-.23h.984V.75a.75.75 0 0 1 1.5 0Zm2.945 8.477c.285.135.718.273 1.305.273s1.02-.138 1.305-.273L13 6.327Zm-10 0c.285.135.718.273 1.305.273s1.02-.138 1.305-.273L3 6.327Z\"></path></svg>"
                      "<span class=\"gc-license-info\" aria-label=\"License\">--</span>"
                      "</div></a></div>\n\n");
  return out;
}

static char *render_x_directive(char *out, const char *attrs, size_t attrs_len) {
  const char *url = NULL;
  size_t url_len = 0;
  if (!extract_attr(attrs, attrs_len, "url", &url, &url_len))
    return NULL;

  char host[256];
  const char *path = NULL;
  size_t path_len = 0;
  if (!parse_url_host_path(url, url_len, host, sizeof(host), &path, &path_len))
    return NULL;
  if (strcmp(host, "x.com") != 0 && strcmp(host, "twitter.com") != 0)
    return NULL;

  /* Match /<user>/status/<digits> */
  if (path_len < 10 || path[0] != '/')
    return NULL;
  const char *p = path + 1;
  const char *pe = path + path_len;
  const char *us = p;
  while (p < pe && (isalnum((unsigned char)*p) || *p == '_'))
    p++;
  size_t ulen = (size_t)(p - us);
  if (ulen == 0 || ulen > 15)
    return NULL;
  if (pe - p < 9 || memcmp(p, "/status/", 8) != 0)
    return NULL;
  p += 8;
  const char *ds = p;
  while (p < pe && isdigit((unsigned char)*p))
    p++;
  size_t dlen = (size_t)(p - ds);
  if (dlen == 0 || dlen > 32)
    return NULL;

  out = BSTR_LIT(out, "\n<figure class=\"x-card\"><blockquote class=\"twitter-tweet\" data-dnt=\"true\"><a href=\"https://twitter.com/");
  out = fio_bstr_write(out, us, ulen);
  out = BSTR_LIT(out, "/status/");
  out = fio_bstr_write(out, ds, dlen);
  out = BSTR_LIT(out, "\">https://x.com/");
  out = fio_bstr_write(out, us, ulen);
  out = BSTR_LIT(out, "/status/");
  out = fio_bstr_write(out, ds, dlen);
  out = BSTR_LIT(out, "</a></blockquote></figure>\n\n");
  return out;
}

static char *render_neodb_directive(char *out, const char *attrs, size_t attrs_len) {
  const char *url = NULL;
  size_t url_len = 0;
  if (!extract_attr(attrs, attrs_len, "url", &url, &url_len))
    return NULL;

  char host[256];
  const char *path = NULL;
  size_t path_len = 0;
  if (!parse_url_host_path(url, url_len, host, sizeof(host), &path, &path_len))
    return NULL;
  if (strcmp(host, "neodb.social") != 0)
    return NULL;

  const char *cats[] = {"/movie/", "/book/", "/music/", "/album/", "/game/", "/tv/season/", "/tv/", "/podcast/"};
  int matched = -1;
  size_t clen = 0;
  for (int i = 0; i < 8; ++i) {
    size_t l = strlen(cats[i]);
    if (path_len > l && strncmp(path, cats[i], l) == 0) {
      matched = i;
      clen = l;
      break;
    }
  }
  if (matched < 0)
    return NULL;

  const char *id = path + clen;
  size_t id_len = path_len - clen;
  while (id_len > 0 && id[id_len - 1] == '/')
    id_len--;
  if (id_len == 0 || id_len > 64)
    return NULL;
  for (size_t i = 0; i < id_len; ++i) {
    unsigned char c = (unsigned char)id[i];
    if (!isalnum(c) && c != '_' && c != '-')
      return NULL;
  }

  int is_square = (matched == 2 || matched == 3 || matched == 7);
  out = BSTR_LIT(out, "\n<div class=\"neodb-card-container\" data-url=\"");
  out = append_html_esc(out, url, url_len);
  out = BSTR_LIT(out, "\"><div class=\"neodb-card neodb-loading ");
  out = BSTR_CSTR(out, is_square ? "music" : "other");
  out = BSTR_LIT(out, "\"></div></div>\n\n");
  return out;
}

/* *****************************************************************************
Line-by-Line Preprocessor (skips fenced code blocks)
***************************************************************************** */

char *embed_preprocess_markdown(const char *md,
                                size_t md_len,
                                FIOBJ link_meta,
                                int enable_link_card) {
  char *out = NULL;
  const char *p = md;
  const char *end = md + md_len;

  int in_fence = 0;
  char fence_char = 0;
  size_t fence_len = 0;

  while (p < end) {
    const char *nl = (const char *)memchr(p, '\n', (size_t)(end - p));
    const char *line_end = nl ? nl : end;
    size_t raw_line_len = (size_t)(line_end - p);
    size_t trimmed_end = raw_line_len;
    if (trimmed_end > 0 && p[trimmed_end - 1] == '\r')
      trimmed_end--;

    /* Trim leading spaces (up to 3 for Markdown fences / directives) */
    size_t lead = 0;
    while (lead < trimmed_end && p[lead] == ' ')
      lead++;

    const char *t = p + lead;
    size_t tlen = trimmed_end - lead;

    /* Track fenced code blocks (``` or ~~~) */
    if (lead <= 3 && tlen >= 3 && (t[0] == '`' || t[0] == '~')) {
      char ch = t[0];
      size_t cnt = 0;
      while (cnt < tlen && t[cnt] == ch)
        cnt++;
      if (!in_fence) {
        in_fence = 1;
        fence_char = ch;
        fence_len = cnt;
      } else if (ch == fence_char && cnt >= fence_len) {
        int only_ws = 1;
        for (size_t k = cnt; k < tlen; ++k) {
          if (t[k] != ' ' && t[k] != '\t') {
            only_ws = 0;
            break;
          }
        }
        if (only_ws)
          in_fence = 0;
      }
    }

    int handled = 0;
    if (!in_fence && tlen >= 5 && t[0] == ':' && t[1] == ':') {
      /* Parse ::name{attrs} */
      const char *ns = t + 2;
      const char *np = ns;
      const char *tend = t + tlen;
      while (np < tend && isalpha((unsigned char)*np))
        np++;
      size_t nlen = (size_t)(np - ns);

      /* Trim trailing whitespace after '}' */
      while (tend > np && (tend[-1] == ' ' || tend[-1] == '\t'))
        tend--;

      if (nlen > 0 && np < tend && *np == '{' && tend[-1] == '}') {
        const char *attrs = np + 1;
        size_t attrs_len = (size_t)((tend - 1) - attrs);
        char *rendered = NULL;

        if (nlen == 4 && memcmp(ns, "link", 4) == 0)
          rendered = render_link_directive(out, attrs, attrs_len, link_meta, enable_link_card);
        else if (nlen == 7 && memcmp(ns, "spotify", 7) == 0)
          rendered = render_spotify_directive(out, attrs, attrs_len);
        else if (nlen == 7 && memcmp(ns, "youtube", 7) == 0)
          rendered = render_youtube_directive(out, attrs, attrs_len);
        else if (nlen == 8 && memcmp(ns, "bilibili", 8) == 0)
          rendered = render_bilibili_directive(out, attrs, attrs_len);
        else if (nlen == 6 && memcmp(ns, "github", 6) == 0)
          rendered = render_github_directive(out, attrs, attrs_len);
        else if (nlen == 1 && ns[0] == 'x')
          rendered = render_x_directive(out, attrs, attrs_len);
        else if (nlen == 5 && memcmp(ns, "neodb", 5) == 0)
          rendered = render_neodb_directive(out, attrs, attrs_len);

        if (rendered) {
          out = rendered;
          handled = 1;
        }
      }
    }

    if (!handled) {
      out = fio_bstr_write(out, p, raw_line_len);
      if (nl)
        out = fio_bstr_write(out, "\n", 1);
    }

    p = nl ? (nl + 1) : end;
  }

  if (!out)
    out = fio_bstr_write(NULL, "", 0);
  return out;
}
