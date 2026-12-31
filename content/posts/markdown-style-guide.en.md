---
title: Quiet Order in Minimal Typography: Markdown Style Guide
pubDate: 2026-12-20
description: A showcase of headings, italic serif emphasis, quotes, lists, task checklists, tables, code blocks, and keyboard shortcuts in Chiri style.
draft: false
---

This post showcases all GitHub Flavored Markdown typography elements supported by this blog. Sizes, line heights, contrast, and spacing follow the reading craft of *Chiri*.

## Text & Emphasis

Body copy pairs `Inter` with system CJK fonts at a calm `1.75` line height. Use **bold** for emphasis, *italic emphasis* to invoke the warm Besley italic serif, ~~strikethrough~~ for revisions, or <mark>highlighted text</mark> alongside keyboard shortcuts like <kbd>Ctrl</kbd> + <kbd>C</kbd>.

Inline code such as `fio_http_listen()` carries a subtle radius and hairline border—legible without interrupting reading flow.

## Quotes & Dividers

> Simplicity is prerequisite for reliability.
> — Edsger W. Dijkstra

![Minimalist Architecture & Geometric Light — Click to open fullscreen lightbox (CC0)](/images/minimal-architecture.jpg)

A thematic break (`---`) renders as a centered monospace `***` ornament, echoing classic printed books.

---

## Lists & Task Lists

Unordered lists use understated circular bullets:

- Native C Markdown rendering (`md4c` + `fio_bstr`)
- Built-in RSS (`/rss.xml`) and Atom (`/atom.xml`) feeds
  - Automatic XML entity escaping
  - Bilingual JSON index endpoint (`/api/posts.json`)

Ordered lists use tabular numerals (`tabular-nums`) for clean alignment:

1. Edit `config.json` to set your title and author name
2. Write your bio in `content/about.md` and `content/about.en.md`
3. Drop Markdown files into `content/posts/` and refresh

Task checklist example:

- [x] Integrate facil.io 0.8.7 event-driven HTTP server
- [x] Replicate Chiri light / dark themes and scroll gradient mask
- [x] Build left-rail TOC reveal, one-click code copy, and zh/en i18n
- [ ] Write your next essay

## Tables

| Component | Implementation | Role |
| :--- | :--- | :--- |
| HTTP Engine | `facil.io 0.8.7` | Async I/O, routing, static assets, Gzip & ETag |
| Markdown | `md4c` (GFM) | CommonMark + tables, task lists, strikethrough |
| Aesthetics | Chiri Style | `Inter` + `Besley`, monochrome code, zero-flash dark mode |

## Code Blocks

Hover the top-right corner of the code block below to reveal the copy button:

```c
/* Sort posts in descending order by publication date */
static int compare_posts_desc(const void *a_, const void *b_) {
  const blog_post_s *a = (const blog_post_s *)a_;
  const blog_post_s *b = (const blog_post_s *)b_;
  if (a->year != b->year)   return b->year - a->year;
  if (a->month != b->month) return b->month - a->month;
  if (a->day != b->day)     return b->day - a->day;
  return strcmp(a->slug, b->slug);
}
```
