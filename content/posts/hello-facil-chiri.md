---
title: 用 C 语言与 facil.io 搭建极简个人博客
pubDate: 2026-12-31
description: 记录如何使用 facil.io 框架与 Chiri 极简排版风格构建一个轻量、极速的原生 C 语言个人博客。
draft: false
---

在现代前端构建工具链越来越庞大的今天，用纯 **C 语言** 写一个个人博客听起来像是一种复古的浪漫。

![纸张与打字机 — 回归纯粹的写作体验（CC0）](/images/vintage-typewriter.jpg)

这个站点由 [facil.io](https://facil.io/) 驱动——一个高性能、事件驱动的 C 语言网络框架；而视觉语言则完整致敬 [astro-chiri](https://github.com/the3ash/astro-chiri) 的 *calm & dustless* 极简主义：克制的留白、细腻的排版、无噪声的单色代码块，以及对阅读体验的绝对专注。

## 为什么选择 facil.io

facil.io（0.8.x `fio-stl`）将事件循环、HTTP/1.1 服务器、静态文件压缩、ETag 缓存、JSON 解析与二进制安全字符串封装在单个头文件中：

- **零外部运行时依赖**：编译后只有一个原生可执行文件，内存占用仅数 MB。
- **事件驱动 I/O**：在 Linux 使用 `epoll`、macOS 使用 `kqueue`、Windows 使用原生套接字轮询。
- **开箱即用的 HTTP 特性**：原生支持动态响应 Gzip 压缩、静态资源缓存与 `304 Not Modified`。

```c
#include "fio_runtime.h"

static void on_request(fio_http_s *h) {
  fio_http_response_header_set(h,
                               FIO_STR_INFO1("content-type"),
                               FIO_STR_INFO1("text/html; charset=utf-8"));
  fio_http_write(h, .buf = "Hello, Chiri!", .len = 13, .finish = 1);
}
```

## 写作与热重载

你不需要重新编译程序就能发布新文章。只需要在 `content/posts/` 目录下新建一个 `.md` 文件，写好 Frontmatter，刷新浏览器即可看到更新：

```markdown
---
title: 我的第一篇文章
pubDate: 2026-12-31
description: 简短摘要
draft: false
---

从这里开始书写正文……
```

如果文件以 `_` 开头（例如 `_draft.md`），或者将 `draft: true` 写入头部元数据，服务器会自动隐藏该草稿，不会出现在首页列表和 RSS 订阅中。

## 设计细节

> 好的排版应当像一块擦拭干净的玻璃，让读者专注于文字本身，而非装饰。

你可以随时修改根目录的 `config.json` 来自定义站点的每一个细节：

- 调整正栏宽度（`contentWidth`，默认 `35rem`）与居中/左对齐布局
- 切换首页文章列表的细线分隔或点状分隔（`postListDottedDivider`）
- 自由切换浅色与深色模式，或默认跟随系统配色
- 在宽屏下自动浮现的极简左侧目录指示线（悬浮可预览章节标题）

---

希望这片轻盈的角落，能陪你写下更多值得留存的文字。
