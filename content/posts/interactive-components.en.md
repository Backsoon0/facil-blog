---
title: Interactive Components: Lightweight MDX Alternative
pubDate: 2026-12-24
description: Using native Web Components inside Markdown in a pure-C facil.io blog—Callout, CounterButton, interactive Tags, and collapsible details with zero Node.js build step.
draft: false
---

Even without a Node.js or JSX compiler for MDX, native browser **Web Components** let you embed clean, interactive Chiri-styled components directly inside Markdown—with zero build pipeline.

---

## Callout

<chiri-callout icon="🙊" framed>Ape shall never kill ape.</chiri-callout>

Omit `framed` for a compact inline note inside prose:

<chiri-callout icon="✦" title="Tip">
Drop <code>&lt;chiri-callout icon="✦" title="Title"&gt;...&lt;/chiri-callout&gt;</code> directly into any <code>.md</code> file—it adapts automatically to light and dark themes.
</chiri-callout>

## Button

<chiri-counter label="Click me"></chiri-counter>

## Tag

Click `+` to add a new tag pill, or `×` to remove one:

<chiri-tag initial="facil.io, Chiri" placeholder="Tag Name"></chiri-tag>

## Tabs

Use `<chiri-tabs>` and `<chiri-tab>` to compare commands or code snippets cleanly in place (supports Left/Right arrow keys)[^tabs]:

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

## Footnotes & Hover Preview

Standard Markdown footnotes `[^id]` and `[^id]: ...` are preprocessed in C[^fn-tip]. Hover or focus a footnote reference to preview it inline, or click to jump smoothly with a subtle highlight.

## Collapsible Details

Native HTML `<details>` elements are styled to match Chiri's minimal card aesthetic:

<details>
<summary>View the Markdown source used on this page</summary>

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

[^tabs]: `<chiri-tabs>` implements native ARIA `tablist`/`tab`/`tabpanel` semantics with zero framework overhead.
[^fn-tip]: Footnote definitions are expanded during C-side Markdown preprocessing and support *italic*, `inline code`, and links.
