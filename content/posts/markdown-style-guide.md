---
title: 极简排版的克制与秩序：Markdown 样式指南
pubDate: 2026-12-20
description: 展示标题、斜体衬线、引用、列表、任务清单、表格、代码块与快捷键等 Chiri 风格排版元素。
draft: false
---

这篇文章用于展示本博客所支持的全部 GitHub Flavored Markdown 排版元素。所有的字号、行高、对比度与间距均遵循 *Chiri* 的阅读规范。

## 文本与强调

正文采用 `Inter` 与系统中文字体搭配，行高保持在 `1.75` 的舒适节奏。你可以使用 **加粗** 突出关键词，使用 *italic emphasis* 唤起 Besley 衬线斜体的温润质感，也可以用 ~~删除线~~ 标记已修订的内容，或者使用 <mark>荧光高亮</mark> 与快捷键 <kbd>Ctrl</kbd> + <kbd>C</kbd>。

行内代码例如 `fio_http_listen()` 会带有微妙的圆角与低对比边框，既清晰可辨，又不会打断视线流动。

## 引用与分隔

> Simplicity is prerequisite for reliability.
> — Edsger W. Dijkstra

![极简建筑光影与几何秩序 — 点击可全屏灯箱预览（CC0）](/images/minimal-architecture.jpg)

使用 `---` 会渲染为居中的极简星号分隔符 `***`，就像传统纸质书中的章节休止符。

---

## 列表与任务清单

无序列表使用淡雅的圆点标记：

- 轻盈的 C 语言原生渲染（`md4c` + `fio_bstr`）
- 支持 RSS (`/rss.xml`) 与 Atom (`/atom.xml`) 订阅
  - 自动转义 XML 特殊字符
  - 支持文章列表 JSON 接口 (`/api/posts.json`)

有序列表采用等宽数字（`tabular-nums`），保证多位数对齐：

1. 编辑 `config.json` 修改站点标题与作者信息
2. 在 `content/about.md` 撰写个人简介
3. 在 `content/posts/` 放入 Markdown 文章并刷新页面

任务清单示例：

- [x] 接入 facil.io 0.8.7 事件驱动 HTTP 服务器
- [x] 复刻 Chiri 浅色 / 深色双主题与滚动渐隐遮罩
- [x] 实现宽屏左侧极简目录与一键复制代码
- [ ] 写下你的下一篇技术笔记

## 表格

| 组件 | 技术方案 | 作用 |
| :--- | :--- | :--- |
| HTTP 引擎 | `facil.io 0.8.7` | 异步 I/O、路由、静态文件、Gzip 与 ETag |
| Markdown | `md4c` (GFM) | CommonMark + 表格、任务列表、删除线 |
| 界面美学 | Chiri 风格 | `Inter` + `Besley`、单色代码、无闪烁暗黑模式 |

## 代码块

将鼠标悬停在下方代码块右上角，会出现极简的复制按钮：

```c
/* 按发布日期倒序排列文章 */
static int compare_posts_desc(const void *a_, const void *b_) {
  const blog_post_s *a = (const blog_post_s *)a_;
  const blog_post_s *b = (const blog_post_s *)b_;
  if (a->year != b->year)   return b->year - a->year;
  if (a->month != b->month) return b->month - a->month;
  if (a->day != b->day)     return b->day - a->day;
  return strcmp(a->slug, b->slug);
}
```
