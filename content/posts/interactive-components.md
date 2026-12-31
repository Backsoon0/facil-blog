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

## 折叠面板 (Details)

原生 `<details>` 标签也已按 Chiri 风格做了极简定制：

<details>
<summary>查看本页使用的 Markdown 源码</summary>

```html
<chiri-callout icon="🙊" framed>Ape shall never kill ape.</chiri-callout>
<chiri-counter label="Click me"></chiri-counter>
<chiri-tag initial="facil.io, Chiri" placeholder="Tag Name"></chiri-tag>
```

</details>
