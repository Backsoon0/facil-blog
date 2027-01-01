#include "blog.h"
#include "fio_runtime.h"
#include "i18n.h"
#include "render.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static blog_store_s g_blog;
static uint64_t g_hmr_last_sig = 0;

static const char CC_HTML_200[] =
    "public, max-age=60, s-maxage=3600, stale-while-revalidate=86400";
static const char CC_FEED_200[] =
    "public, max-age=300, s-maxage=3600, stale-while-revalidate=86400";
static const char CC_NOT_FOUND[] = "public, max-age=60";

/* *****************************************************************************
Helpers: Query Parsing, Accept-Encoding, Redirects, Cached Response Sender
***************************************************************************** */

static int extract_query_lang(fio_str_info_s query,
                              const char **out_val,
                              size_t *out_len) {
  if (!query.buf || !query.len)
    return 0;
  const char *p = query.buf;
  const char *end = query.buf + query.len;
  while (p < end) {
    const char *amp = (const char *)memchr(p, '&', (size_t)(end - p));
    const char *seg_end = amp ? amp : end;
    if (seg_end - p >= 7 && memcmp(p, "lang=", 5) == 0) {
      *out_val = p + 5;
      *out_len = (size_t)(seg_end - (p + 5));
      return 1;
    }
    if (!amp)
      break;
    p = amp + 1;
  }
  return 0;
}

static int ascii_ieq(const char *a, const char *b, size_t len) {
  for (size_t i = 0; i < len; ++i) {
    if (tolower((unsigned char)a[i]) != tolower((unsigned char)b[i]))
      return 0;
  }
  return 1;
}

/* Parse Accept-Encoding header for `tok` (e.g. "br", "gzip"), respecting q=0. */
static int accept_encoding_has(fio_str_info_s hdr, const char *tok, size_t tok_len) {
  if (!hdr.buf || !hdr.len)
    return 0;
  const char *p = hdr.buf;
  const char *end = hdr.buf + hdr.len;
  while (p < end) {
    const char *comma = (const char *)memchr(p, ',', (size_t)(end - p));
    const char *item_end = comma ? comma : end;

    const char *s = p;
    while (s < item_end && (*s == ' ' || *s == '\t'))
      s++;
    const char *tok_end = s;
    while (tok_end < item_end && *tok_end != ';' && *tok_end != ' ' && *tok_end != '\t')
      tok_end++;

    if ((size_t)(tok_end - s) == tok_len && ascii_ieq(s, tok, tok_len)) {
      /* Check optional ;q=... parameter */
      const char *semi = (const char *)memchr(tok_end, ';', (size_t)(item_end - tok_end));
      while (semi && semi < item_end) {
        const char *q = semi + 1;
        while (q < item_end && (*q == ' ' || *q == '\t'))
          q++;
        if (item_end - q >= 2 && (q[0] == 'q' || q[0] == 'Q') && q[1] == '=') {
          q += 2;
          while (q < item_end && (*q == ' ' || *q == '\t'))
            q++;
          int nonzero = 0;
          int has_digit = 0;
          while (q < item_end && (*q == '.' || (*q >= '0' && *q <= '9'))) {
            if (*q >= '1' && *q <= '9')
              nonzero = 1;
            if (*q >= '0' && *q <= '9')
              has_digit = 1;
            q++;
          }
          if (has_digit && !nonzero)
            return 0; /* explicitly q=0 */
        }
        semi = (const char *)memchr(semi + 1, ';', (size_t)(item_end - (semi + 1)));
      }
      return 1;
    }

    if (!comma)
      break;
    p = comma + 1;
  }
  return 0;
}

static void send_redirect(fio_http_s *h, size_t status, const char *location) {
  fio_http_status_set(h, status);
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("location"),
                               FIO_STR_INFO1((char *)location));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("cache-control"),
                               FIO_STR_INFO1("public, max-age=3600"));
  fio_http_finish(h);
}

static void send_cached_response(fio_http_s *h,
                                 size_t status,
                                 const char *content_type,
                                 const char *cache_control,
                                 const blog_cached_resp_s *resp,
                                 int copy_body) {
  if (!resp || !resp->body) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }

  const char *body = resp->body;
  size_t body_len = resp->body_len;
  const char *enc = NULL;
  const char *etag = resp->etag_raw;
  size_t etag_len = resp->etag_raw_len;

  if (resp->br_body || resp->gz_body) {
    fio_str_info_s ae =
        fio_http_request_header(h, FIO_STR_INFO2((char *)"accept-encoding", 15), 0);
    if (resp->br_body && accept_encoding_has(ae, "br", 2)) {
      body = resp->br_body;
      body_len = resp->br_len;
      enc = "br";
      etag = resp->etag_br;
      etag_len = resp->etag_br_len;
    } else if (resp->gz_body && accept_encoding_has(ae, "gzip", 4)) {
      body = resp->gz_body;
      body_len = resp->gz_len;
      enc = "gzip";
      etag = resp->etag_gz;
      etag_len = resp->etag_gz_len;
    }
  }

  fio_http_status_set(h, status);
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("content-type"),
                               FIO_STR_INFO1((char *)content_type));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("server"),
                               FIO_STR_INFO1("facil.io/" FIO_VERSION_STRING));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("x-content-type-options"),
                               FIO_STR_INFO1("nosniff"));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("x-frame-options"),
                               FIO_STR_INFO1("SAMEORIGIN"));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("permissions-policy"),
                               FIO_STR_INFO1("camera=(), microphone=(), geolocation=()"));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("referrer-policy"),
                               FIO_STR_INFO1("strict-origin-when-cross-origin"));
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("vary"),
                               FIO_STR_INFO1("Accept-Encoding"));
  if (cache_control) {
    fio_http_response_header_set(h,
                                 FIO_STR_INFO1("cache-control"),
                                 FIO_STR_INFO1((char *)cache_control));
  }

  if (status == 200 && etag_len > 0) {
    fio_http_response_header_set(h,
                                 FIO_STR_INFO1("etag"),
                                 FIO_STR_INFO2((char *)etag, etag_len));
    if (fio_http_etag_is_match(h)) {
      fio_http_status_set(h, 304);
      fio_http_finish(h);
      return;
    }
  }

  if (enc) {
    fio_http_response_header_set(h,
                                 FIO_STR_INFO1("content-encoding"),
                                 FIO_STR_INFO1((char *)enc));
  }

  fio_http_write(h,
                 .buf = body,
                 .len = body_len,
                 .copy = copy_body,
                 .finish = 1);
}

static int require_get_or_head(fio_http_s *h) {
  if (!fio_http_method_is_get(h) && !fio_http_method_is_head(h)) {
    fio_http_status_set(h, 405);
    fio_http_response_header_set(h,
                                 FIO_STR_INFO1("allow"),
                                 FIO_STR_INFO1("GET, HEAD"));
    fio_http_write(h, .buf = "Method Not Allowed", .len = 18, .finish = 1);
    return 0;
  }
  return 1;
}

/* Redirect legacy ?lang=en / ?lang=zh links to path-prefixed canonical URLs. */
static int maybe_redirect_query_lang(fio_http_s *h,
                                     const char *zh_target,
                                     const char *en_target) {
  const char *qval = NULL;
  size_t qlen = 0;
  if (!extract_query_lang(fio_http_query(h), &qval, &qlen))
    return 0;
  blog_lang_e lang = i18n_parse_lang(qval, qlen, BLOG_LANG_ZH);
  send_redirect(h, 302, (lang == BLOG_LANG_EN) ? en_target : zh_target);
  return 1;
}

/* *****************************************************************************
Route Handlers
***************************************************************************** */

static void serve_feed(fio_http_s *h,
                       blog_lang_e lang,
                       const char *zh_url,
                       const char *en_url,
                       const char *content_type,
                       int kind) {
  if (!require_get_or_head(h))
    return;
  if (maybe_redirect_query_lang(h, zh_url, en_url))
    return;
  blog_store_maybe_reload(&g_blog);
  const blog_snapshot_s *snap = blog_store_acquire(&g_blog);
  if (!snap) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }
  int li = (lang == BLOG_LANG_EN) ? 1 : 0;
  const blog_cached_resp_s *resp = NULL;
  if (kind == 0)
    resp = &snap->rss[li];
  else if (kind == 1)
    resp = &snap->atom[li];
  else
    resp = &snap->posts_json[li];

  send_cached_response(h, 200, content_type, CC_FEED_200, resp, !g_blog.no_reload);
  blog_store_release(&g_blog, snap);
}

static void on_rss_zh(fio_http_s *h) {
  serve_feed(h, BLOG_LANG_ZH, "/rss.xml", "/en/rss.xml",
             "application/rss+xml; charset=utf-8", 0);
}

static void on_rss_en(fio_http_s *h) {
  serve_feed(h, BLOG_LANG_EN, "/rss.xml", "/en/rss.xml",
             "application/rss+xml; charset=utf-8", 0);
}

static void on_atom_zh(fio_http_s *h) {
  serve_feed(h, BLOG_LANG_ZH, "/atom.xml", "/en/atom.xml",
             "application/atom+xml; charset=utf-8", 1);
}

static void on_atom_en(fio_http_s *h) {
  serve_feed(h, BLOG_LANG_EN, "/atom.xml", "/en/atom.xml",
             "application/atom+xml; charset=utf-8", 1);
}

static void on_api_posts_zh(fio_http_s *h) {
  serve_feed(h, BLOG_LANG_ZH, "/api/posts.json", "/en/api/posts.json",
             "application/json; charset=utf-8", 2);
}

static void on_api_posts_en(fio_http_s *h) {
  serve_feed(h, BLOG_LANG_EN, "/api/posts.json", "/en/api/posts.json",
             "application/json; charset=utf-8", 2);
}

static void serve_music_partial(fio_http_s *h, blog_lang_e lang) {
  if (!require_get_or_head(h))
    return;
  blog_store_maybe_reload(&g_blog);
  const blog_snapshot_s *snap = blog_store_acquire(&g_blog);
  if (!snap) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }
  int li = (lang == BLOG_LANG_EN) ? 1 : 0;
  if (!snap->config.music_enabled || !snap->music_partial[li].body) {
    send_cached_response(h,
                         404,
                         "text/html; charset=utf-8",
                         CC_NOT_FOUND,
                         &snap->not_found[li],
                         !g_blog.no_reload);
    blog_store_release(&g_blog, snap);
    return;
  }
  send_cached_response(h,
                       200,
                       "text/html; charset=utf-8",
                       CC_FEED_200,
                       &snap->music_partial[li],
                       !g_blog.no_reload);
  blog_store_release(&g_blog, snap);
}

static void on_music_partial_zh(fio_http_s *h) {
  serve_music_partial(h, BLOG_LANG_ZH);
}

static void on_music_partial_en(fio_http_s *h) {
  serve_music_partial(h, BLOG_LANG_EN);
}

static void on_robots_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;
  blog_store_maybe_reload(&g_blog);
  const blog_snapshot_s *snap = blog_store_acquire(&g_blog);
  if (!snap) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }
  send_cached_response(h,
                       200,
                       "text/plain; charset=utf-8",
                       CC_FEED_200,
                       &snap->robots_txt,
                       !g_blog.no_reload);
  blog_store_release(&g_blog, snap);
}

static void on_sitemap_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;
  blog_store_maybe_reload(&g_blog);
  const blog_snapshot_s *snap = blog_store_acquire(&g_blog);
  if (!snap) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }
  send_cached_response(h,
                       200,
                       "application/xml; charset=utf-8",
                       CC_FEED_200,
                       &snap->sitemap_xml,
                       !g_blog.no_reload);
  blog_store_release(&g_blog, snap);
}

static void on_blog_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;

  fio_str_info_s path = fio_http_path(h);
  const char *p = path.buf ? path.buf : "/";
  size_t plen = path.len;

  /* Normalize /zh and /zh/... aliases to canonical root paths */
  if ((plen == 3 && memcmp(p, "/zh", 3) == 0) ||
      (plen == 4 && memcmp(p, "/zh/", 4) == 0)) {
    send_redirect(h, 301, "/");
    return;
  }
  if (plen > 4 && memcmp(p, "/zh/", 4) == 0 && plen < 220) {
    const char *rest = p + 4;
    size_t rest_len = plen - 4;
    /* Strip extra leading slashes to prevent protocol-relative open redirects (//host) */
    while (rest_len > 0 && rest[0] == '/') {
      rest++;
      rest_len--;
    }
    int safe = 1;
    for (size_t i = 0; i < rest_len; ++i) {
      unsigned char c = (unsigned char)rest[i];
      if (c <= 0x20 || c == 0x7f || c == '\\') {
        safe = 0;
        break;
      }
    }
    if (safe) {
      char loc[256];
      snprintf(loc, sizeof(loc), "/%.*s", (int)rest_len, rest);
      send_redirect(h, 301, loc);
      return;
    }
  }

  /* Canonicalize /en -> /en/ */
  if (plen == 3 && memcmp(p, "/en", 3) == 0) {
    send_redirect(h, 301, "/en/");
    return;
  }

  /* Detect /en/ language prefix */
  blog_lang_e lang = BLOG_LANG_ZH;
  const char *sub = p;
  size_t sub_len = plen;
  if (plen >= 4 && memcmp(p, "/en/", 4) == 0) {
    lang = BLOG_LANG_EN;
    sub = p + 3; /* starts with '/' */
    sub_len = plen - 3;
  }

  /* Home page: "/" or "/index.html" (or "/en/" / "/en/index.html") */
  int is_home =
      (sub_len == 0 || (sub_len == 1 && sub[0] == '/') ||
       (sub_len == 11 && memcmp(sub, "/index.html", 11) == 0));

  /* Legacy ?lang= query support -> 302 redirect to clean language path */
  const char *qval = NULL;
  size_t qlen = 0;
  if (extract_query_lang(fio_http_query(h), &qval, &qlen)) {
    blog_lang_e q_lang = i18n_parse_lang(qval, qlen, BLOG_LANG_ZH);
    if (is_home) {
      send_redirect(h, 302, (q_lang == BLOG_LANG_EN) ? "/en/" : "/");
      return;
    }
    const char *slug = sub;
    size_t slug_len = sub_len;
    while (slug_len > 0 && slug[0] == '/') {
      slug++;
      slug_len--;
    }
    while (slug_len > 0 && slug[slug_len - 1] == '/') {
      slug_len--;
    }
    int ok = (slug_len > 0 && slug_len < 180);
    for (size_t i = 0; i < slug_len && ok; ++i) {
      unsigned char c = (unsigned char)slug[i];
      if (c <= 0x20 || c == 0x7f || c == '/' || c == '\\')
        ok = 0;
    }
    if (ok) {
      char loc[256];
      snprintf(loc,
               sizeof(loc),
               "%s/%.*s/",
               (q_lang == BLOG_LANG_EN) ? "/en" : "",
               (int)slug_len,
               slug);
      send_redirect(h, 302, loc);
      return;
    }
  }

  blog_store_maybe_reload(&g_blog);
  const blog_snapshot_s *snap = blog_store_acquire(&g_blog);
  if (!snap) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }

  int li = (lang == BLOG_LANG_EN) ? 1 : 0;
  int copy_body = !g_blog.no_reload;

  if (is_home) {
    if (sub_len == 11 && memcmp(sub, "/index.html", 11) == 0) {
      blog_store_release(&g_blog, snap);
      send_redirect(h, 301, (lang == BLOG_LANG_EN) ? "/en/" : "/");
      return;
    }
    send_cached_response(h,
                         200,
                         "text/html; charset=utf-8",
                         CC_HTML_200,
                         &snap->home[li],
                         copy_body);
    blog_store_release(&g_blog, snap);
    return;
  }

  /* Strip leading '/' and optional trailing '/' to extract slug */
  const char *slug = sub;
  size_t slug_len = sub_len;
  while (slug_len > 0 && slug[0] == '/') {
    slug++;
    slug_len--;
  }
  while (slug_len > 0 && slug[slug_len - 1] == '/') {
    slug_len--;
  }

  int valid_slug = (slug_len > 0 && slug_len < 180);
  for (size_t i = 0; i < slug_len && valid_slug; ++i) {
    if (slug[i] == '/' || slug[i] == '\\' || slug[i] == '\0')
      valid_slug = 0;
  }

  if (valid_slug) {
    if (snap->config.bangumi_enabled && slug_len == 7 &&
        memcmp(slug, "bangumi", 7) == 0 && snap->bangumi[li].body) {
      if (plen == 0 || p[plen - 1] != '/') {
        const char *loc = (lang == BLOG_LANG_EN) ? "/en/bangumi/" : "/bangumi/";
        blog_store_release(&g_blog, snap);
        send_redirect(h, 301, loc);
        return;
      }
      send_cached_response(h,
                           200,
                           "text/html; charset=utf-8",
                           CC_HTML_200,
                           &snap->bangumi[li],
                           copy_body);
      blog_store_release(&g_blog, snap);
      return;
    }

    const blog_slug_entry_s *entry = blog_snapshot_find_slug(snap, slug, slug_len);
    if (entry && entry->page[li].body) {
      if (plen == 0 || p[plen - 1] != '/') {
        char loc[256];
        snprintf(loc,
                 sizeof(loc),
                 "%s/%.*s/",
                 (lang == BLOG_LANG_EN) ? "/en" : "",
                 (int)slug_len,
                 slug);
        blog_store_release(&g_blog, snap);
        send_redirect(h, 301, loc);
        return;
      }
      send_cached_response(h,
                           200,
                           "text/html; charset=utf-8",
                           CC_HTML_200,
                           &entry->page[li],
                           copy_body);
      blog_store_release(&g_blog, snap);
      return;
    }
  }

  /* 404 Page Not Found */
  send_cached_response(h,
                       404,
                       "text/html; charset=utf-8",
                       CC_NOT_FOUND,
                       &snap->not_found[li],
                       copy_body);
  blog_store_release(&g_blog, snap);
}

/* *****************************************************************************
Dev-mode WebSocket Live Hot-Reload (/__hmr, disabled under --no-reload)
***************************************************************************** */

static int on_hmr_auth(fio_http_s *h) {
  fio_str_info_s origin =
      fio_http_request_header(h, FIO_STR_INFO2((char *)"origin", 6), 0);
  if (!origin.buf || !origin.len)
    return 0; /* non-browser client without Origin header */

  const char *p = origin.buf;
  size_t len = origin.len;
  if (len > 8 && ascii_ieq(p, "https://", 8)) {
    p += 8;
    len -= 8;
  } else if (len > 7 && ascii_ieq(p, "http://", 7)) {
    p += 7;
    len -= 7;
  } else {
    return -1;
  }

  const char *slash = (const char *)memchr(p, '/', len);
  size_t auth_len = slash ? (size_t)(slash - p) : len;

  fio_str_info_s host =
      fio_http_request_header(h, FIO_STR_INFO2((char *)"host", 4), 0);
  if (!host.buf || host.len != auth_len)
    return -1;
  return ascii_ieq(p, host.buf, auth_len) ? 0 : -1;
}

static void on_hmr_open(fio_http_s *h) {
  fio_http_subscribe(h,
                     .channel = FIO_BUF_INFO1("blog:hmr"),
                     .on_message = FIO_HTTP_WEBSOCKET_SUBSCRIBE_DIRECT_TEXT);
}

static void on_hmr_http(fio_http_s *h) {
  fio_http_status_set(h, 426);
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("upgrade"),
                               FIO_STR_INFO1("websocket"));
  fio_http_write(h, .buf = "Upgrade Required", .len = 16, .finish = 1);
}

static int on_hmr_tick(void *udata1, void *udata2) {
  (void)udata1;
  (void)udata2;
  blog_store_maybe_reload(&g_blog);
  const blog_snapshot_s *snap = blog_store_acquire(&g_blog);
  if (!snap)
    return 0;
  uint64_t sig = snap->signature;
  blog_store_release(&g_blog, snap);

  if (sig != g_hmr_last_sig) {
    g_hmr_last_sig = sig;
    char msg[64];
    int n = snprintf(msg,
                     sizeof(msg),
                     "{\"type\":\"reload\",\"sig\":\"%08llx\"}",
                     (unsigned long long)(sig & 0xFFFFFFFFULL));
    if (n > 0 && (size_t)n < sizeof(msg)) {
      fio_pubsub_publish(.channel = FIO_BUF_INFO1("blog:hmr"),
                         .message = FIO_BUF_INFO2(msg, (size_t)n));
    }
  }
  return 0;
}

static void on_hmr_start(void *udata1, void *udata2) {
  (void)udata1;
  (void)udata2;
  fio_io_run_every(.fn = on_hmr_tick, .every = 800, .repetitions = -1);
}

/* *****************************************************************************
Environment Helpers & Entry Point
***************************************************************************** */

static int ascii_ieq_cstr(const char *a, const char *b) {
  size_t la = strlen(a);
  size_t lb = strlen(b);
  return (la == lb) && ascii_ieq(a, b, la);
}

static int env_is_truthy(const char *name) {
  const char *v = getenv(name);
  if (!v || !v[0])
    return 0;
  return (strcmp(v, "1") == 0 || ascii_ieq_cstr(v, "true") ||
          ascii_ieq_cstr(v, "yes"));
}

static int env_is_prod(void) {
  const char *v = getenv("BLOG_ENV");
  if (!v || !v[0])
    return 0;
  return (ascii_ieq_cstr(v, "prod") || ascii_ieq_cstr(v, "production"));
}

int main(int argc, char const *argv[]) {
  static fio_io_async_s http_queue;

  fio_cli_start(
      argc,
      argv,
      0,
      0,
      "Personal blog powered by facil.io " FIO_VERSION_STRING
      " (Chiri minimalist theme, zh/en i18n).",
      FIO_CLI_PRINT_HEADER("Server"),
      FIO_CLI_STRING("--bind -b (0.0.0.0) Address to bind to."),
      FIO_CLI_INT("--port -p (0) TCP port to listen on (default: $PORT or 3000)."),
      FIO_CLI_INT("--threads -t (2) Number of worker threads."),
      FIO_CLI_STRING("--config -c (config.json) Path to site config.json."),
      FIO_CLI_BOOL("--no-reload Disable hot-reload polling (production mode)."),
      FIO_CLI_BOOL("--log -v Enable HTTP request access logging."));

  const char *config_path = fio_cli_get("-c");
  if (!config_path || !config_path[0])
    config_path = "config.json";

  int no_reload = fio_cli_get_bool("--no-reload") ||
                  env_is_truthy("BLOG_NO_RELOAD") || env_is_prod();

  blog_store_init(&g_blog, config_path, no_reload);
  blog_store_reload(&g_blog);

  const blog_snapshot_s *init_snap = blog_store_acquire(&g_blog);
  if (!init_snap) {
    FIO_LOG_FATAL("Failed to initialize blog snapshot");
    blog_store_destroy(&g_blog);
    fio_cli_end();
    return 1;
  }

  const char *bind_addr = fio_cli_get("-b");
  if (!bind_addr || !bind_addr[0])
    bind_addr = "0.0.0.0";

  int port = fio_cli_get_i("-p");
  if (port <= 0 || port > 65535) {
    const char *env_port = getenv("PORT");
    if (env_port && env_port[0])
      port = atoi(env_port);
  }
  if (port <= 0 || port > 65535)
    port = 3000;

  int threads = fio_cli_get_i("-t");
  if (threads < 1)
    threads = 1;

  char public_dir[256];
  snprintf(public_dir, sizeof(public_dir), "%s", init_snap->config.public_dir);
  size_t entry_count = init_snap->post_count;
  g_hmr_last_sig = init_snap->signature;
  blog_store_release(&g_blog, init_snap);

  char url_buf[256];
  snprintf(url_buf, sizeof(url_buf), "http://%s:%d", bind_addr, port);

  fio_io_async_attach(&http_queue, (uint32_t)threads);

  fio_http_listener_s *listener = fio_http_listen(
      url_buf,
      .on_http = on_blog_request,
      .on_open = no_reload ? NULL : on_hmr_open,
      .public_folder = FIO_STR_INFO1(public_dir),
      .max_age = 31536000,
      .compress_static = 1,
      .compress_dynamic = 0,
      .queue = &http_queue,
      .log = fio_cli_get_bool("-v"));

  if (!listener) {
    FIO_LOG_FATAL("Could not start facil.io HTTP server on %s", url_buf);
    blog_store_destroy(&g_blog);
    fio_cli_end();
    return 1;
  }

  fio_http_route(listener, "/rss.xml", .on_http = on_rss_zh);
  fio_http_route(listener, "/en/rss.xml", .on_http = on_rss_en);
  fio_http_route(listener, "/atom.xml", .on_http = on_atom_zh);
  fio_http_route(listener, "/en/atom.xml", .on_http = on_atom_en);
  fio_http_route(listener, "/api/posts.json", .on_http = on_api_posts_zh);
  fio_http_route(listener, "/en/api/posts.json", .on_http = on_api_posts_en);
  fio_http_route(listener, "/partials/music.html", .on_http = on_music_partial_zh);
  fio_http_route(listener, "/en/partials/music.html", .on_http = on_music_partial_en);
  fio_http_route(listener, "/robots.txt", .on_http = on_robots_request);
  fio_http_route(listener, "/sitemap.xml", .on_http = on_sitemap_request);
  if (!no_reload) {
    fio_http_route(listener,
                   "/__hmr",
                   .on_http = on_hmr_http,
                   .on_authenticate_websocket = on_hmr_auth,
                   .on_open = on_hmr_open);
    fio_io_defer(on_hmr_start, NULL, NULL);
  }

  FIO_LOG_INFO("\n"
               "  facil.io Personal Blog (Chiri Theme · zh/en i18n)\n"
               "  --------------------------------------------------\n"
               "  Local:   http://localhost:%d/  (EN: /en/)\n"
               "  RSS:     http://localhost:%d/rss.xml\n"
               "  Sitemap: http://localhost:%d/sitemap.xml\n"
               "  Mode:    %s\n"
               "  Engine:  " FIO_POLL_ENGINE_STR "\n"
               "  Threads: %d\n"
               "  Entries: %zu\n"
               "  Press Ctrl+C to stop.\n",
               port,
               port,
               port,
               no_reload ? "production (no-reload, lock-free)" : "dev (hot-reload)",
               threads,
               entry_count);

  fio_io_start(0);

  blog_store_destroy(&g_blog);
  fio_cli_end();
  return 0;
}
