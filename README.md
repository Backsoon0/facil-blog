# facil.io + Chiri 极简个人博客

基于 C 语言高性能事件驱动框架 **[facil.io](https://facil.io/) (0.8.7 `fio-stl`)** 构建的个人博客引擎，界面风格深度还原 **[astro-chiri](https://github.com/the3ash/astro-chiri)** 的 *calm & dustless* 极简阅读美学。

## 特性

- **原生 C 语言驱动**：基于 `facil.io` 异步事件循环、内置 HTTP/1.1 服务器、静态文件服务、动态 Gzip 压缩、ETag / `304 Not Modified` 自动缓存，以及 `X-Frame-Options`、`Permissions-Policy`、`HttpOnly; SameSite=Lax` 等安全加固。
- **Chiri 极简美学**：
  - `Inter` + `Besley-Italic` 排版，支持中英文混排与等宽数字日期（`tabular-nums`）。
  - 浅色 / 深色双主题（默认跟随系统，无闪烁手动切换）。
  - 首页文章列表悬停聚焦淡化效果、可配置细线 / 点状分隔符与日期位置。
  - 文章页宽屏固定左侧 `index` 返回按钮、悬停全显极简目录（鼠标下方黑色聚焦、其余灰色）、滚动顶栏渐隐遮罩、单色代码高亮、一键复制代码与点击图片磨砂灯箱预览。
- **中英双语 i18n**：
  - 顶栏与页脚内置 `EN` / `中文` 切换按钮，支持 `?lang=en|zh` 与 `chiri_lang` Cookie 持久化。
  - 支持双语简介（`content/about.md`、`content/about.en.md`）及同 slug 双语文章（`post.md`、`post.en.md`）。
- **完整内嵌内容指令（兼容 `astro-chiri`）**：
  - 支持 `::link`、`::github`、`::bilibili`、`::youtube`、`::spotify`、`::x`、`::neodb` 7 种 Markdown 短语法，链接卡片支持 `content/link-cards.json` 与内联属性覆盖。
- **本地离线 KaTeX 数学公式**：
  - `md4c` 原生解析 `$...$` 与 `$$...$$`，仅在含公式的文章按需加载本地 `public/vendor/katex/` 资源（零 CDN 依赖）。
- **轻量交互式 Web Components（零构建替代 MDX）**：
  - 可在 `.md` 中直接使用 `<chiri-callout>`、`<chiri-counter>`、`<chiri-tag>` 与定制 `<details>` 折叠面板。
- **写作热重载与订阅**：
  - 修改 `config.json`、`content/` 或前端样式/脚本后刷新浏览器即生效，无需重启服务；内置 `/rss.xml`（RFC 822）、`/atom.xml` 与 `/api/posts.json`。

## 目录结构

```text
├── config.json              # 站点配置（标题、作者、宽度、日期格式、功能开关等）
├── content/
│   ├── about.md / .en.md    # 中英文首页简介
│   ├── link-cards.json      # ::link 链接卡片元数据缓存
│   └── posts/               # Markdown 博客文章（文件名即 URL slug，*.en.md 为英文版）
├── public/
│   ├── css/                 # Chiri 样式表 (fonts.css / global.css / post.css)
│   ├── js/                  # 交互、目录、卡片懒加载、KaTeX 与 Web Components (chiri.js)
│   ├── fonts/               # Inter & Besley-Italic 字体
│   ├── images/              # CC0 摄影素材与文章配图
│   └── vendor/katex/        # 本地离线 KaTeX 样式、脚本与数学字体
├── src/
│   ├── fio_runtime.c/.h     # facil.io 0.8.7 运行时封装
│   ├── i18n.c/.h            # 中英双语词条系统
│   ├── config.c/.h          # JSON 配置解析 (FIOBJ)
│   ├── embed.c/.h           # 7 种 Chiri 内嵌指令预处理器
│   ├── blog.c/.h            # Markdown 扫描、Frontmatter、TOC、KaTeX 检测与热重载
│   ├── render.c/.h          # HTML / RSS / Atom / JSON 服务端渲染
│   └── main.c               # facil.io HTTP 服务与路由入口
└── third_party/
    ├── fio-stl.h            # facil.io 0.8.7 单头文件库
    └── md4c/                # MIT 协议 C 语言 Markdown 解析器
```

## 构建与运行

### 方式一：GNU Make（Windows MinGW64 / Linux / macOS）

```bash
make                     # Windows MinGW 可运行 mingw32-make
./blog.exe -p 3000 -v    # Windows
./blog -p 3000 -v        # Linux / macOS
```

### 方式二：CMake

```bash
cmake -B build
cmake --build build --config Release
./build/blog.exe -p 3000 -v
```

启动后访问：`http://localhost:3000/`

### 常用启动参数

| 参数 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `-p, --port` | `3000` | 监听端口 |
| `-b, --bind` | `0.0.0.0` | 绑定地址 |
| `-t, --threads` | `2` | 工作线程数 |
| `-c, --config` | `config.json` | 配置文件路径 |
| `-v, --log` | 关闭 | 开启 HTTP 访问日志 |

## 写一篇新文章

在 `content/posts/` 下新建 `my-post.md`（如需英文版，可再新建 `my-post.en.md`）：

```markdown
---
title: 文章标题
pubDate: 2026-12-31
description: 文章简介（用于 meta description 和 RSS）
draft: false
---

正文内容……支持 $E = mc^2$ 公式、::github{repo="facil-io/cstl"} 卡片以及 <chiri-callout> 组件。
```

保存后刷新页面即可访问 `http://localhost:3000/my-post/`。以 `_` 开头的文件或 `draft: true` 的文章会自动作为草稿隐藏。
