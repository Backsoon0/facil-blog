---
title: 交互式组件示例：用 Web Components 替代 MDX
pubDate: 2026-12-24
description: 无需 Node.js 与打包编译，在纯 C 语言 facil.io 博客的 Markdown 中直接使用 Chiri 风格的交互组件（Callout、Counter、Tag 与折叠面板）。
draft: false
---

在纯 C 语言驱动的博客里，虽然不运行 Node.js / JSX 的 MDX 编译器，但借助浏览器原生的 **Web Components** 与 HTML，你依然可以在 Markdown 中优雅地编写交互组件——零构建步骤，保存即生效。

---

## 提示框 (Callout)

<chiri-callout icon="🙊" framed>Ape shall never kill ape.</chiri-callout>

也可以去掉 `framed` 属性，作为文章内嵌的简洁提示框使用：

<chiri-callout icon="✦" title="小贴士">
在任意 <code>.md</code> 文件中直接书写 <code>&lt;chiri-callout icon="✦" title="标题"&gt;...&lt;/chiri-callout&gt;</code> 即可渲染，自动适配浅色与深色模式。
</chiri-callout>

## 交互计数器 (Button)

<chiri-counter label="Click me"></chiri-counter>

## 交互标签 (Tag)

点击 `+` 按钮可以添加新标签，点击 `×` 可以移除标签：

<chiri-tag initial="facil.io, Chiri" placeholder="Tag Name"></chiri-tag>

## 选项卡 (Tabs)

使用 `<chiri-tabs>` 与 `<chiri-tab>` 可以在同一位置优雅地对比多段代码或平台指令（支持左右方向键切换）[^tabs]：

<chiri-tabs>
<chiri-tab label="GNU Make" active>

```bash
make && ./blog -p 3000 -v
```

</chiri-tab>
<chiri-tab label="CMake">

```bash
cmake -B build && cmake --build build --config Release
```

</chiri-tab>
<chiri-tab label="Docker">

```bash
docker build -t facil-blog . && docker run --rm -p 8080:8080 facil-blog
```

</chiri-tab>
</chiri-tabs>

## 脚注与悬停预览 (Footnotes)

支持标准 Markdown 脚注语法 `[^id]` 与 `[^id]: 说明`[^fn-tip]。鼠标悬停或键盘聚焦在脚注编号上即可弹出极简预览卡片，点击则会平滑跳转并高亮对应条目。

## 折叠面板 (Details)

原生 `<details>` 标签也已按 Chiri 风格做了极简定制：

<details>
<summary>查看本页使用的 Markdown 源码</summary>

```html
<chiri-callout icon="🙊" framed>Ape shall never kill ape.</chiri-callout>
<chiri-counter label="Click me"></chiri-counter>
<chiri-tag initial="facil.io, Chiri" placeholder="Tag Name"></chiri-tag>
<chiri-tabs>
  <chiri-tab label="GNU Make" active>...</chiri-tab>
  <chiri-tab label="CMake">...</chiri-tab>
</chiri-tabs>
```

</details>

[^tabs]: `<chiri-tabs>` 原生实现 ARIA `tablist`/`tab`/`tabpanel` 语义，无需引入任何前端框架。
[^fn-tip]: 脚注定义在 C 后端预处理阶段完成解析，并支持 *斜体*、`行内代码` 与链接等 Markdown 语法。
