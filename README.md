# facil.io + Chiri 极简个人博客

基于 C 语言高性能事件驱动框架 **[facil.io](https://facil.io/) (0.8.7 `fio-stl`)** 构建的个人博客引擎，界面风格深度还原 **[astro-chiri](https://github.com/the3ash/astro-chiri)** 的 *calm & dustless* 极简阅读美学。

## 特性

- **原生 C 语言驱动与高性能缓存**：基于 `facil.io` 异步事件循环、内置 HTTP/1.1 服务器与静态文件服务；采用**不可变引用计数快照**预渲染 HTML / Feed / Sitemap，预压缩 **Brotli (`br`) 与 Gzip (`gz`)**，配合 O(1) slug 哈希查找、ETag / `304 Not Modified`、`Cache-Control` 与 `Vary: Accept-Encoding` 缓存头。生产模式（`--no-reload`）读取路径完全无锁。
- **安全加固**：内置 `X-Content-Type-Options: nosniff`、`X-Frame-Options: SAMEORIGIN`、`Permissions-Policy`、`Referrer-Policy` 等响应头；默认关闭内置 TLS（`FIO_NO_TLS=1`），建议由反向代理 / CDN 终止 TLS。
- **Chiri 极简美学**：
  - `Inter` + `Besley-Italic` 排版，支持中英文混排与等宽数字日期（`tabular-nums`）。
  - 浅色 / 深色双主题（默认跟随系统，无闪烁手动切换）。
  - 首页文章列表悬停聚焦淡化效果、可配置细线 / 点状分隔符、日期位置及移动端标题换行引导线。
  - 文章页宽屏固定左侧 `index` 返回按钮、悬停全显极简目录（鼠标下方黑色聚焦、其余灰色）、滚动顶栏渐隐遮罩、单色代码高亮、一键复制代码、上下篇导航（`上一篇` / `下一篇` / `Newer` / `Older`）、右下角浮动返回顶部按钮。
  - 磨砂图片灯箱，支持滚轮缩放、拖拽平移、双指缩放与全屏预览。
- **路径式双语 i18n 与规范化重定向**：
  - 中文站点位于 `/`，英文站点位于 `/en/`；顶栏与页脚内置 `EN` / `中文` 切换按钮。
  - 支持双语简介（`content/about.md`、`content/about.en.md`）及同 slug 双语文章（`post.md`、`post.en.md`）。
  - 自动规范 URL：旧 `?lang=en|zh` 查询参数 `302` 重定向至对应路径；`/zh`、`/zh/...`、`/en`、`/index.html`、`/en/index.html` 及缺末尾斜杠的文章路径 `301` 重定向至规范地址。
- **SEO、结构化数据与订阅**：
  - 自动输出 `canonical`、`hreflang`（`zh-CN` / `en` / `x-default`）、Open Graph（含 `og:image`）、Twitter Card（有图时为 `summary_large_image`）及 Schema.org JSON-LD（`WebSite` / `BlogPosting`）。
  - 内置双语 `/rss.xml`（RFC 822）、`/atom.xml`、`/api/posts.json`，以及 `/robots.txt` 与带 `xhtml:link` 多语言标注的 `/sitemap.xml`。
- **完整内嵌内容指令（兼容 `astro-chiri`）**：
  - 支持 `::link`、`::github`、`::bilibili`、`::youtube`、`::spotify`、`::x`、`::neodb` 7 种 Markdown 短语法，链接卡片支持 `content/link-cards.json` 与内联属性覆盖。
- **本地离线 KaTeX 数学公式**：
  - `md4c` 原生解析 `$...$` 与 `$$...$$`，仅在含公式的文章按需加载本地 `public/vendor/katex/` 资源（零 CDN 依赖）。
- **悬停预加载与无刷新转场**：悬停/聚焦站内链接提前缓存 HTML，点击时结合 View Transitions API 平滑替换页面内容并按需加载 `post.css` 与 KaTeX，阅读切换接近 SPA 手感。
- **站内即时搜索弹窗（`<chiri-search>`）**：通过顶栏搜索按钮或 `Ctrl/Cmd+K`、`/` 快捷键唤起，直接消费 `/api/posts.json` 与 `/en/api/posts.json`，支持多词过滤、关键词高亮与全键盘导航。
- **构建期 C 预渲染与按需拆分 JS**：
  - 代码单色语法高亮、复制代码外层按钮、`<chiri-callout>`、`<chiri-tabs>` 静态结构与图片 `<figure><figcaption>` 均在 C 端快照构建期完成预渲染（客户端零 CPU、零首屏抖动）。
  - 前端脚本按功能拆分为核心包（`chiri.js`）与按需模块（`post` / `lightbox` / `embeds` / `footnotes` / `widgets` / `search` 懒加载 / `hmr` 仅开发模式），由 C 后端按每篇文章实际内容精准注入。
- **静态资源预压缩与 WebSocket 自动热更新**：
  - `scripts/minify.py` 可将 `public/css/` 与 `public/js/` 下的源码压缩为 `*.min.css` / `*.min.js`；运行时在压缩文件存在且不旧于源文件时优先使用，否则自动回退源文件。
  - 开发模式内置定时器检查 `config.json`、`content/` 及前端资源变更，重建快照后通过 `facil.io` 原生 WebSocket（`/__hmr` + Pub/Sub）推送至浏览器并原位无刷新更新正文（保留滚动位置）；生产模式（`--no-reload` 或环境变量）完全关闭轮询与 `/__hmr` 端点，保持读取路径无锁。

## 目录结构

```text
├── .github/workflows/       # 安全审计与质量 CI（CodeQL / Gitleaks / Sanitizers / Static Analysis / Trivy）
├── config.json              # 站点配置（标题、作者、宽度、日期格式、ogImage、功能开关等）
├── Makefile                 # GNU Make 构建、压缩（minify）、运行与清理脚本
├── CMakeLists.txt           # CMake 构建配置
├── Dockerfile               # 多阶段镜像构建（gcc:13-bookworm -> debian:bookworm-slim）
├── cloudbuild.yaml          # 可选的 Cloud Build -> Artifact Registry -> Cloud Run 部署流水线
├── .dockerignore            # Docker 构建上下文排除列表
├── .gcloudignore            # gcloud run deploy --source 排除列表
├── scripts/
│   └── minify.py            # 零依赖 CSS / JS 压缩脚本（可选使用 node --check 校验 JS）
├── content/
│   ├── about.md / .en.md    # 中英文首页简介
│   ├── link-cards.json      # ::link 链接卡片元数据缓存
│   └── posts/               # Markdown 博客文章（文件名即 URL slug，*.en.md 为英文版）
├── public/
│   ├── css/                 # Chiri 样式表（fonts / global / post 及其 .min.css）
│   ├── js/                  # 核心运行时与按需分包（chiri / post / lightbox / embeds / footnotes / widgets / search / hmr）
│   ├── fonts/               # Inter & Besley-Italic 字体
│   ├── images/              # CC0 摄影素材与文章配图
│   ├── vendor/katex/        # 本地离线 KaTeX 样式、脚本与数学字体
│   └── favicon.svg          # 站点图标
├── src/
│   ├── fio_runtime.c/.h     # facil.io 0.8.7 运行时封装（默认 FIO_NO_TLS=1）
│   ├── i18n.c/.h            # 中英双语词条系统
│   ├── config.c/.h          # JSON 配置解析 (FIOBJ)
│   ├── embed.c/.h           # 7 种 Chiri 内嵌指令预处理器
│   ├── markdown_ext.c/.h    # GFM 脚注与 <chiri-callout> / <chiri-tabs> C 端预渲染
│   ├── html_enhance.c/.h    # C 端单色语法高亮、复制按钮包装、图片 figure 与按需特性检测
│   ├── blog.c/.h            # Markdown 扫描、Frontmatter、TOC、快照缓存、hash 路由与热重载
│   ├── render.c/.h          # HTML / SEO / JSON-LD / RSS / Atom / JSON / robots / sitemap / 按需脚本注入
│   └── main.c               # facil.io HTTP 服务、路由、开发 WebSocket HMR 与 CLI/环境变量入口
└── third_party/
    ├── fio-stl.h            # facil.io 0.8.7 单头文件库
    └── md4c/                # MIT 协议 C 语言 Markdown 解析器
```

## 构建、压缩与运行

### 方式一：GNU Make（Windows MinGW64 / Linux / macOS）

```bash
make                     # Windows MinGW 可运行 mingw32-make
./blog.exe -p 3000 -v    # Windows
./blog -p 3000 -v        # Linux / macOS
make run                 # 构建并以 -p 3000 -v 启动
make clean               # 清理编译产物
```

### 方式二：CMake

```bash
cmake -B build
cmake --build build --config Release
./build/blog.exe -p 3000 -v
```

> 默认禁用内置 TLS / OpenSSL 自动检测（`FIO_NO_TLS=1`）。若确需让二进制直接提供 TLS，请在编译选项中传入 `-DBLOG_ENABLE_TLS`。

### 静态资源压缩（`scripts/minify.py`）

修改 `public/css/` 或 `public/js/` 下的源文件后，可运行零依赖压缩脚本生成或更新对应的 `*.min.css` 与 `*.min.js`：

```bash
make minify              # 等价于 python scripts/minify.py
```

- **CSS 压缩**：移除注释与多余空白，保留引号字符串、`calc()`/`color-mix()` 的 `+`/`-` 间距以及 `@media`/`@supports` 中 `and`/`not`/`or` 与 `(` 之间的空格（不影响 `:not(`），并移除 `}` 前多余的分号。
- **JS 压缩**：基于词法扫描保留字符串、模板字符串、正则字面量与 ASI 必需换行；若系统安装了 `node`，会自动执行 `node --check` 校验语法。
- **可选依赖**：即使不运行此脚本或环境未安装 Python，站点仍可正常构建和运行，服务端会自动回退加载未压缩的源文件。

启动后访问：`http://localhost:3000/`（英文版：`http://localhost:3000/en/`）

### 启动参数

| 参数 | 默认值 | 说明 |
| :--- | :--- | :--- |
| `-p, --port` | `$PORT` 或 `3000` | 监听端口 |
| `-b, --bind` | `0.0.0.0` | 绑定地址 |
| `-t, --threads` | `2` | 工作线程数 |
| `-c, --config` | `config.json` | 配置文件路径 |
| `--no-reload` | 关闭 | 关闭热重载轮询，启用无锁生产模式 |
| `-v, --log` | 关闭 | 开启 HTTP 访问日志 |

### 环境变量

| 变量 | 说明 |
| :--- | :--- |
| `PORT` | 未显式指定 `-p` 时作为监听端口 |
| `BLOG_NO_RELOAD` | 设为 `1`、`true` 或 `yes` 时等效于 `--no-reload` |
| `BLOG_ENV` | 设为 `prod` 或 `production` 时等效于 `--no-reload` |
| `THREADS` | 仅在 Docker 容器启动脚本中读取（默认 `1`），传入 `-t` |

## 路由与接口

| 路径 | 说明 |
| :--- | :--- |
| `/`、`/en/` | 中英文首页（`/zh`、`/zh/...`、`/en`、`/index.html` 自动 `301` 规范化） |
| `/<slug>/`、`/en/<slug>/` | 中英文文章页（缺失末尾斜杠自动 `301` 补全） |
| `?lang=zh\|en` | 兼容旧查询参数，`302` 重定向至对应路径式 URL |
| `/rss.xml`、`/en/rss.xml` | 中英文 RSS 2.0 订阅源（RFC 822） |
| `/atom.xml`、`/en/atom.xml` | 中英文 Atom 订阅源 |
| `/api/posts.json`、`/en/api/posts.json` | 中英文文章列表 JSON API |
| `/robots.txt` | 爬虫规则与 `Sitemap` 地址 |
| `/sitemap.xml` | 站点地图（含双语 `xhtml:link` `hreflang` 标注） |

> `facil.io` 的 `compress_static` 会在运行期于 `public/` 下自动生成 `*.br` / `*.gz` 静态压缩缓存文件（已在 `.gitignore`、`.dockerignore` 与 `.gcloudignore` 中忽略）。

## 站点配置（`config.json`）

关键配置项说明：

- **`site`**：`website`（用于 `canonical`、`sitemap.xml`、RSS/Atom 与 JSON-LD 的绝对地址）、`title` / `titleEn`、`description` / `descriptionEn`、`author`、`language`（默认 `zh-CN`），以及可选的默认分享图 `ogImage`、页脚 ICP 备案号 `icp`（如 `"京ICP备XXXXXXXX号-1"`，自动链接至工信部备案系统）与公安备案号 `police`（如 `"京公网安备 11010502000000号"`，自动提取数字拼接查询链接至全国互联网安全管理服务平台）。未配置时页脚不渲染备案行。
- **`general`**：`contentWidth`（当前配置为 `46rem`，程序内置默认 `35rem`，合法范围 `25rem`–`50rem`）、`centeredLayout`、`themeToggle`、`search`（站内即时搜索开关，默认 `true`）、`postListDottedDivider`、`footer`、`fadeAnimation`。
- **`date`**：`dateFormat`（支持 `YYYY-MM-DD`、`MM-DD-YYYY`、`DD-MM-YYYY`、`MONTH DAY YYYY`、`DAY MONTH YYYY`）、`dateSeparator`、`dateOnRight`。
- **`post`**：`readingTime`、`toc`、`copyCode`、`imageViewer`、`linkCard`、`katex` 开关。
- **`paths`**：`contentDir`（默认 `content`）、`publicDir`（默认 `public`）。

## 写一篇新文章

在 `content/posts/` 下新建 `my-post.md`（如需英文版，可再新建 `my-post.en.md`）：

```markdown
---
title: 文章标题
pubDate: 2026-12-31
updatedDate: 2026-12-31
description: 文章简介（用于 meta description、Open Graph 和 RSS）
image: /images/minimal-architecture.jpg
draft: false
---

正文内容……支持 $E = mc^2$ 公式、::github{repo="facil-io/cstl"} 卡片以及 <chiri-callout> 组件。
```

常用 Frontmatter 字段：

- `title`：文章标题（缺省使用 slug）。
- `pubDate`（别名 `date`）：发布日期。
- `updatedDate`（别名 `lastmod` / `updated`）：可选的更新日期（用于 `article:modified_time`、`dateModified`、Atom 与 sitemap）。
- `image`（别名 `cover` / `ogImage`）：可选的封面 / 分享图；未指定时自动提取正文第一张安全图片。
- `description`：文章摘要。
- `lang`：可选，覆盖从文件名推断的语言。
- `draft`：设为 `true` 时隐藏；以 `_` 开头的文件也会自动作为草稿忽略。

保存后在开发模式下刷新页面即可访问 `http://localhost:3000/my-post/`（英文版：`http://localhost:3000/en/my-post/`）。

## 容器化与 Cloud Run 部署

### Docker 本地运行

```bash
docker build -t facil-blog .
docker run --rm -p 8080:8080 facil-blog
```

镜像采用多阶段构建（`gcc:13-bookworm` 编译并 `strip` → `debian:bookworm-slim`），以非 root 用户 `blog` 运行，默认环境变量为 `PORT=8080`、`THREADS=1`、`BLOG_NO_RELOAD=1`，并通过 `exec` 直接转发 `SIGTERM` 信号。

### Cloud Build / Cloud Run

仓库内提供了可选的 [cloudbuild.yaml](cloudbuild.yaml)（构建镜像 → 推送 Artifact Registry → 部署至 Cloud Run）：

```bash
gcloud builds submit --config=cloudbuild.yaml --project=<PROJECT_ID> --region=<REGION> \
  --substitutions=_REGION=<REGION>,_SERVICE=facil-blog,_REPO=cloud-run-source-deploy,_TAG=v1
```

可按需覆盖 `_REGION`、`_SERVICE`、`_REPO`、`_TAG` 等替换变量。

## CI 与安全审计

`.github/workflows/` 下配置了 5 个自动化工作流（推送至 `main` 时触发）：

| 工作流 | 说明 |
| :--- | :--- |
| `codeql.yml` | CodeQL `c-cpp` 语义安全分析 |
| `gitleaks.yml` | Gitleaks 密钥泄露扫描 |
| `static-analysis.yml` | GCC `-fanalyzer`、Clang-Tidy 与 Cppcheck 静态分析 |
| `sanitizers.yml` | ASan + UBSan（路由/模糊/内存泄漏检查）与 TSan（并发负载 + 热重载） |
| `hardening-trivy.yml` | Checksec 二进制加固审计与 Trivy Docker 镜像漏洞扫描（`CRITICAL`/`HIGH`） |
