---
title: KaTeX 数学公式示例
pubDate: 2026-12-28
description: 展示原生 md4c 解析与本地离线 KaTeX 渲染的行内公式与块级公式，并按需加载、自动适配浅色与深色模式。
draft: false
---

本博客已内置 **KaTeX** 数学公式渲染能力：C 端由 `md4c` 原生解析 `$...$` 与 `$$...$$`，并且仅在包含公式的文章页面按需加载本地离线 KaTeX 资源（无外部 CDN 依赖）。

---

## 基础示例

- 行内公式：质能方程 $E = mc^2$，欧拉恒等式 $e^{i\pi} + 1 = 0$，高斯积分 $\int_{-\infty}^{+\infty} e^{-x^2}\,dx = \sqrt{\pi}$。
- 块级公式（数学归纳法求和推导）：

$$
\sum_{i=1}^{k+1} i = \left(\sum_{i=1}^{k} i\right) + (k+1)
$$

$$
= \frac{k(k+1)}{2} + k + 1
$$

$$
= \frac{k(k+1) + 2(k+1)}{2}
$$

$$
= \frac{(k+1)(k+2)}{2}
$$

$$
= \frac{(k+1)\bigl((k+1)+1\bigr)}{2}
$$

## 矩阵与方程组

$$
\mathbf{A} = \begin{pmatrix}
a_{11} & a_{12} & \cdots & a_{1n} \\
a_{21} & a_{22} & \cdots & a_{2n} \\
\vdots & \vdots & \ddots & \vdots \\
a_{m1} & a_{m2} & \cdots & a_{mn}
\end{pmatrix}
$$

$$
f(x) = \begin{cases}
x^2, & x \ge 0 \\
-x, & x < 0
\end{cases}
$$

---

## 参考

- [KaTeX 支持的函数文档](https://katex.org/docs/supported.html)
