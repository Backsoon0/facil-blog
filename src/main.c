#include "blog.h"
#include "fio_runtime.h"
#include "i18n.h"
#include "render.h"

#include <stdio.h>
#include <string.h>

static blog_store_s g_blog;

/* *****************************************************************************
Language Resolution (Query ?lang= -> Cookie chiri_lang -> config.json default)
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

static blog_lang_e resolve_request_lang(fio_http_s *h) {
  fio_lock(&g_blog.lock);
  blog_lang_e def_lang = i18n_parse_lang(g_blog.config.site_language,
                                         strlen(g_blog.config.site_language),
                                         BLOG_LANG_ZH);
  fio_unlock(&g_blog.lock);

  /* 1. Explicit query parameter (?lang=en or ?lang=zh) persists via cookie */
  const char *qval = NULL;
  size_t qlen = 0;
  if (extract_query_lang(fio_http_query(h), &qval, &qlen)) {
    blog_lang_e lang = i18n_parse_lang(qval, qlen, def_lang);
    const char *code = i18n_get(lang)->code;
    fio_http_cookie_set(h,
                        .name = FIO_STR_INFO1("chiri_lang"),
                        .value = FIO_STR_INFO1((char *)code),
                        .path = FIO_STR_INFO1("/"),
                        .max_age = 31536000,
                        .same_site = FIO_HTTP_COOKIE_SAME_SITE_LAX,
                        .http_only = 1);
    return lang;
  }

  /* 2. Stored cookie preference */
  fio_str_info_s ck = fio_http_cookie(h, "chiri_lang", 10);
  if (ck.buf && ck.len >= 2)
    return i18n_parse_lang(ck.buf, ck.len, def_lang);

  /* 3. Default site language from config.json */
  return def_lang;
}

/* *****************************************************************************
HTTP Response Helper (with automatic ETag + security headers)
***************************************************************************** */

static void send_bstr_response(fio_http_s *h,
                               size_t status,
                               const char *content_type,
                               char *body_bstr) {
  if (!body_bstr) {
    fio_http_status_set(h, 500);
    fio_http_write(h, .buf = "Internal Server Error", .len = 21, .finish = 1);
    return;
  }

  size_t len = fio_bstr_len(body_bstr);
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
                               FIO_STR_INFO1("Cookie, Accept-Encoding"));

  if (status == 200) {
    uint64_t hash = fio_risky_hash(body_bstr, len, 0x517cc1b727220a95ULL);
    char etag_buf[24];
    snprintf(etag_buf, sizeof(etag_buf), "\"%016llx\"", (unsigned long long)hash);
    fio_http_response_header_set(h,
                                 FIO_STR_INFO1("etag"),
                                 FIO_STR_INFO1(etag_buf));
    fio_http_response_header_set(h,
                                 FIO_STR_INFO1("cache-control"),
                                 FIO_STR_INFO1("no-cache"));
  }

  fio_http_write(h,
                 .buf = body_bstr,
                 .len = len,
                 .dealloc = (void (*)(void *))fio_bstr_free,
                 .copy = 0,
                 .finish = 1);
}

/* *****************************************************************************
Route Handlers
***************************************************************************** */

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

static void on_rss_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;
  blog_store_maybe_reload(&g_blog);
  blog_lang_e lang = resolve_request_lang(h);
  fio_lock(&g_blog.lock);
  char *xml = render_rss_feed(&g_blog, lang);
  fio_unlock(&g_blog.lock);
  send_bstr_response(h, 200, "application/rss+xml; charset=utf-8", xml);
}

static void on_atom_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;
  blog_store_maybe_reload(&g_blog);
  blog_lang_e lang = resolve_request_lang(h);
  fio_lock(&g_blog.lock);
  char *xml = render_atom_feed(&g_blog, lang);
  fio_unlock(&g_blog.lock);
  send_bstr_response(h, 200, "application/atom+xml; charset=utf-8", xml);
}

static void on_api_posts_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;
  blog_store_maybe_reload(&g_blog);
  blog_lang_e lang = resolve_request_lang(h);
  fio_lock(&g_blog.lock);
  char *json = render_posts_json(&g_blog, lang);
  fio_unlock(&g_blog.lock);
  send_bstr_response(h, 200, "application/json; charset=utf-8", json);
}

static void on_blog_request(fio_http_s *h) {
  if (!require_get_or_head(h))
    return;

  blog_store_maybe_reload(&g_blog);
  blog_lang_e lang = resolve_request_lang(h);

  fio_str_info_s path = fio_http_path(h);

  /* Home page: "/" or "/index.html" */
  if (path.len == 0 ||
      (path.len == 1 && path.buf[0] == '/') ||
      (path.len == 11 && memcmp(path.buf, "/index.html", 11) == 0)) {
    fio_lock(&g_blog.lock);
    char *html = render_home_page(&g_blog, lang);
    fio_unlock(&g_blog.lock);
    send_bstr_response(h, 200, "text/html; charset=utf-8", html);
    return;
  }

  /* Strip leading '/' and optional trailing '/' to extract slug */
  const char *slug = path.buf;
  size_t slug_len = path.len;
  while (slug_len > 0 && slug[0] == '/') {
    slug++;
    slug_len--;
  }
  while (slug_len > 0 && slug[slug_len - 1] == '/') {
    slug_len--;
  }

  /* Reject nested paths or path traversal */
  int valid_slug = (slug_len > 0 && slug_len < 180);
  for (size_t i = 0; i < slug_len && valid_slug; ++i) {
    if (slug[i] == '/' || slug[i] == '\\' || slug[i] == '\0')
      valid_slug = 0;
  }

  if (valid_slug) {
    fio_lock(&g_blog.lock);
    const blog_post_s *post = blog_store_find_post(&g_blog, slug, slug_len, lang);
    if (post) {
      char *html = render_post_page(&g_blog, post, lang);
      fio_unlock(&g_blog.lock);
      send_bstr_response(h, 200, "text/html; charset=utf-8", html);
      return;
    }
    fio_unlock(&g_blog.lock);
  }

  /* 404 Page Not Found */
  fio_lock(&g_blog.lock);
  char *html = render_404_page(&g_blog, lang);
  fio_unlock(&g_blog.lock);
  send_bstr_response(h, 404, "text/html; charset=utf-8", html);
}

/* *****************************************************************************
Entry Point
***************************************************************************** */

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
      FIO_CLI_INT("--port -p (3000) TCP port to listen on."),
      FIO_CLI_INT("--threads -t (2) Number of worker threads."),
      FIO_CLI_STRING("--config -c (config.json) Path to site config.json."),
      FIO_CLI_BOOL("--log -v Enable HTTP request access logging."));

  const char *config_path = fio_cli_get("-c");
  if (!config_path || !config_path[0])
    config_path = "config.json";

  blog_store_init(&g_blog, config_path);
  blog_store_reload(&g_blog);

  const char *bind_addr = fio_cli_get("-b");
  if (!bind_addr || !bind_addr[0])
    bind_addr = "0.0.0.0";
  int port = fio_cli_get_i("-p");
  if (port <= 0 || port > 65535)
    port = 3000;
  int threads = fio_cli_get_i("-t");
  if (threads < 1)
    threads = 1;

  char url_buf[256];
  snprintf(url_buf, sizeof(url_buf), "http://%s:%d", bind_addr, port);

  fio_io_async_attach(&http_queue, (uint32_t)threads);

  fio_http_listener_s *listener = fio_http_listen(
      url_buf,
      .on_http = on_blog_request,
      .public_folder = FIO_STR_INFO1(g_blog.config.public_dir),
      .max_age = 0,
      .compress_static = 1,
      .compress_dynamic = 1,
      .queue = &http_queue,
      .log = fio_cli_get_bool("-v"));

  if (!listener) {
    FIO_LOG_FATAL("Could not start facil.io HTTP server on %s", url_buf);
    blog_store_destroy(&g_blog);
    fio_cli_end();
    return 1;
  }

  fio_http_route(listener, "/rss.xml", .on_http = on_rss_request);
  fio_http_route(listener, "/atom.xml", .on_http = on_atom_request);
  fio_http_route(listener, "/api/posts.json", .on_http = on_api_posts_request);

  FIO_LOG_INFO("\n"
               "  facil.io Personal Blog (Chiri Theme · zh/en i18n)\n"
               "  --------------------------------------------------\n"
               "  Local:   http://localhost:%d/\n"
               "  RSS:     http://localhost:%d/rss.xml\n"
               "  Engine:  " FIO_POLL_ENGINE_STR "\n"
               "  Threads: %d\n"
               "  Entries: %zu\n"
               "  Press Ctrl+C to stop.\n",
               port,
               port,
               threads,
               g_blog.post_count);

  fio_io_start(0);

  blog_store_destroy(&g_blog);
  fio_cli_end();
  return 0;
}
