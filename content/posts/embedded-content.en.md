---
title: Embedded Content: Link Cards, GitHub, Video & Media
pubDate: 2026-12-26
description: A complete showcase of all 7 Chiri-compatible Markdown embed directives: Link Card, GitHub repo card, Bilibili, YouTube, Spotify, X Post, and NeoDB.
draft: false
---

This blog natively supports all 7 *astro-chiri* Markdown embed directives—write a single directive line instead of verbose raw HTML:

```text
::link{url="https://facil.io/"}
::github{repo="facil-io/cstl"}
::bilibili{url="https://www.bilibili.com/video/BV1Vm421W7pX/"}
::youtube{url="https://www.youtube.com/watch?v=GlhV-OKHecI"}
::spotify{url="https://open.spotify.com/track/41Y0ch6R3jzpJOZv6nhf9Z"}
::x{url="https://x.com/DAVID_LYNCH/status/1174367510893752321"}
::neodb{url="https://neodb.social/movie/1bhogjXkNnlWWM0bf6aj8P"}
```

## Link Card

Link cards read metadata from `content/link-cards.json` and also accept optional inline `title`, `description`, and `image` attributes:

::link{url="https://facil.io/"}

::link{url="https://chiri.the3ash.com/" title="Chiri — Minimal Astro Blog Theme" description="A calm and dustless space for writing, focused on whitespace and reading clarity."}

## GitHub Repository Card

Lazily fetches repository avatar, description, stars, forks, and SPDX license from the GitHub API with 1-hour client caching:

::github{repo="facil-io/cstl"}

::github{repo="the3ash/astro-chiri"}

## Bilibili Video

Paste any Bilibili video URL or specify `id="BV..."`:

::bilibili{url="https://www.bilibili.com/video/BV1Vm421W7pX/"}

## YouTube Video

Supports `youtube.com/watch?v=`, `youtu.be/`, and `youtube.com/embed/` URLs:

::youtube{url="https://www.youtube.com/embed/GlhV-OKHecI"}

## Spotify

Supports tracks, albums, playlists, artists, episodes, and shows:

::spotify{url="https://open.spotify.com/track/41Y0ch6R3jzpJOZv6nhf9Z"}

## X Post

Lazily loads official X / Twitter embeds synchronized with the active light or dark theme:

::x{url="https://x.com/DAVID_LYNCH/status/1174367510893752321"}

## NeoDB Card

Supports NeoDB movies, books, music, albums, games, TV shows, and podcasts (gracefully falls back to a clean link card when offline):

::neodb{url="https://neodb.social/movie/1bhogjXkNnlWWM0bf6aj8P"}
