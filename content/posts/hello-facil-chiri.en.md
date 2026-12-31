---
title: Building a Minimalist Personal Blog in C with facil.io
pubDate: 2026-12-31
description: Notes on combining the facil.io C web framework with Chiri's quiet minimalist typography into a fast native personal blog.
draft: false
---

At a time when frontend build pipelines grow heavier by the month, writing a personal blog in pure **C** feels like a quiet act of craftsmanship.

![Paper & Typewriter — Returning to calm, focused writing (CC0)](/images/vintage-typewriter.jpg)

This site is powered by [facil.io](https://facil.io/)—a high-performance, event-driven C networking framework—while its visual language pays tribute to the *calm & dustless* minimalism of [astro-chiri](https://github.com/the3ash/astro-chiri): generous whitespace, refined typography, monochrome code blocks, and complete focus on reading.

## Why facil.io

facil.io (`0.8.x` `fio-stl`) packages an event loop, HTTP/1.1 server, static file compression, ETag caching, JSON parsing, and binary-safe strings into a single header library:

- **Zero external runtime dependencies**: compiles down to a single native binary using only a few megabytes of memory.
- **Event-driven I/O**: uses `epoll` on Linux, `kqueue` on macOS, and native socket polling on Windows.
- **Batteries-included HTTP**: dynamic Gzip compression, static asset caching, and automatic `304 Not Modified` responses out of the box.

```c
#include "fio_runtime.h"

static void on_request(fio_http_s *h) {
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("content-type"),
                               FIO_STR_INFO1("text/html; charset=utf-8"));
  fio_http_write(h, .buf = "Hello, Chiri!", .len = 13, .finish = 1);
}
```

## Writing & Hot Reload

You never need to recompile to publish a new post. Just drop a `.md` file into `content/posts/` with frontmatter, and refresh your browser:

```markdown
---
title: My First Post
pubDate: 2026-12-31
description: A short summary
draft: false
---

Start writing here...
```

Files prefixed with `_` (such as `_draft.md`) or marked `draft: true` are automatically hidden from the post list and RSS feeds. To publish an English translation alongside a Chinese post, simply create `<slug>.en.md` using the same slug.

## Design Details

> Good typography should feel like a clean pane of glass—letting the reader focus on the words rather than the ornament.

You can customize the site anytime in `config.json`:

- Adjust reading width (`contentWidth`, default `35rem`) and centered vs. left-aligned layout
- Switch between hairline and dotted post-list dividers (`postListDottedDivider`)
- Toggle light/dark themes or follow the system color scheme automatically
- Hover the minimalist left-rail TOC bars on wide screens to reveal every heading at a glance

---

May this quiet corner carry words worth keeping.
