---
title: Handling HTTP & Memory Safety Gracefully in C
pubDate: 2026-12-08
description: Exploring facil.io's binary-safe strings (fio_bstr), reference-counted FIOBJ values, and zero-copy HTTP response delivery.
draft: false
---

When writing web services in C, the hardest bugs rarely live in routing logic—they hide in string concatenation and buffer lifetime management. Manual `strcat` or `snprintf` bookkeeping easily invites truncation or out-of-bounds bugs.

## Binary-Safe Strings with `fio_bstr`

facil.io ships `fio_bstr`, a dynamic string that stores length and capacity in a hidden header while remaining directly usable as a standard `char *`:

```c
char *html = fio_bstr_write(NULL, "<h1>", 4);
html = fio_bstr_write(html, "Hello, World", 12);
html = fio_bstr_write(html, "</h1>", 5);

/* Hand ownership directly to the HTTP response; freed automatically once sent */
fio_http_write(h,
               .buf = html,
               .len = fio_bstr_len(html),
               .dealloc = (void (*)(void *))fio_bstr_free,
               .copy = 0,
               .finish = 1);
```

The pairing of `.copy = 0` with `.dealloc` is especially clean: the server streams your HTML buffer with zero extra copies and automatically releases it once the socket finishes flushing—even if the client disconnects mid-response.

## Parsing Configuration with `FIOBJ`

Reading `config.json` requires no third-party JSON dependency thanks to `fiobj_json_parse` and JavaScript-style path lookups via `fiobj_json_find`:

```c
size_t consumed = 0;
FIOBJ root = fiobj_json_parse2(json_text, json_len, &consumed);
FIOBJ title = fiobj_json_find(root, FIO_STR_INFO1("site.title"));
if (FIOBJ_TYPE_IS(title, FIOBJ_T_STRING)) {
  fio_str_info_s s = fiobj2cstr(title);
  printf("Site title: %.*s\n", (int)s.len, s.buf);
}
fiobj_free(root);
```

## Performance Through Restraint

![Misty Alpine Peaks & Pines — Calm and lightweight (CC0)](/images/misty-mountain.jpg)

Even with live HTML rendering, dynamic Gzip compression, bilingual content resolution, and automatic hot-reload checks, local response latency stays comfortably sub-millisecond. Sometimes the best engineering choice is choosing fewer layers of abstraction for clearer control.
