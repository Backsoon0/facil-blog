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

## Collapsible Details

Native HTML `<details>` elements are styled to match Chiri's minimal card aesthetic:

<details>
<summary>View the Markdown source used on this page</summary>

```html
<chiri-callout icon="🙊" framed>Ape shall never kill ape.</chiri-callout>
<chiri-counter label="Click me"></chiri-counter>
<chiri-tag initial="facil.io, Chiri" placeholder="Tag Name"></chiri-tag>
```

</details>
