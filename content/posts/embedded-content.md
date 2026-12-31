---
title: 内嵌内容演示：卡片、音视频与社交动态
pubDate: 2026-12-26
description: 完整演示 Chiri 风格的 7 种内嵌指令：Link Card、GitHub 仓库卡片、Bilibili、YouTube、Spotify、X 推文与 NeoDB 书影音卡片。
draft: false
---

本博客已原生支持与 *astro-chiri* 一致的 7 种 Markdown 内嵌指令，无需手写冗长的 HTML，直接写单行指令即可：

```text
::link{url="https://facil.io/"}
::github{repo="facil-io/cstl"}
::bilibili{url="https://www.bilibili.com/video/BV1Vm421W7pX/"}
::youtube{url="https://www.youtube.com/watch?v=GlhV-OKHecI"}
::spotify{url="https://open.spotify.com/track/41Y0ch6R3jzpJOZv6nhf9Z"}
::x{url="https://x.com/DAVID_LYNCH/status/1174367510893752321"}
::neodb{url="https://neodb.social/movie/1bhogjXkNnlWWM0bf6aj8P"}
```

## 链接卡片 (Link Card)

链接卡片优先读取 `content/link-cards.json` 中的标题、摘要与封面图，也支持直接在指令里内联覆盖 `title` / `description` / `image`：

::link{url="https://facil.io/"}

::link{url="https://chiri.the3ash.com/" title="Chiri — Minimal Astro Blog Theme" description="一处安静、无尘的极简写作空间，注重留白与纯粹的阅读体验。"}

## GitHub 仓库卡片

自动从 GitHub API 获取仓库头像、简介、Star、Fork 与开源协议，并缓存 1 小时：

::github{repo="facil-io/cstl"}

::github{repo="the3ash/astro-chiri"}

## Bilibili 视频

支持直接粘贴 B 站视频链接或 `id="BV..."`：

::bilibili{url="https://www.bilibili.com/video/BV1Vm421W7pX/"}

## YouTube 视频

支持 `youtube.com/watch?v=`、`youtu.be/` 与 `youtube.com/embed/` 链接：

::youtube{url="https://www.youtube.com/embed/GlhV-OKHecI"}

## Spotify 音乐

支持单曲（`track`）、专辑（`album`）、歌单（`playlist`）与播客（`episode` / `show`）：

::spotify{url="https://open.spotify.com/track/41Y0ch6R3jzpJOZv6nhf9Z"}

## X (Twitter) 推文

自动跟随当前浅色 / 深色主题加载官方推文卡片：

::x{url="https://x.com/DAVID_LYNCH/status/1174367510893752321"}

## NeoDB 书影音游卡片

支持 NeoDB 电影、书籍、音乐、专辑、游戏与播客条目（网络不可达时会自动降级为简洁链接卡片）：

::neodb{url="https://neodb.social/movie/1bhogjXkNnlWWM0bf6aj8P"}
