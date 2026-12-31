---
title: KaTeX Math Examples
pubDate: 2026-12-28
description: Demonstrating native md4c math parsing and locally bundled offline KaTeX rendering for inline and display equations.
draft: false
---

This blog includes built-in **KaTeX** support for rendering mathematical expressions: `md4c` parses `$...$` and `$$...$$` natively in C, and KaTeX assets are served locally and loaded on demand only on pages containing equations.

---

## Examples

- Inline math: mass–energy equivalence $E = mc^2$, Euler's identity $e^{i\pi} + 1 = 0$, and the Gaussian integral $\int_{-\infty}^{+\infty} e^{-x^2}\,dx = \sqrt{\pi}$.
- Block math:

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

## Matrices & Piecewise Functions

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

## Reference

- [KaTeX Supported Functions](https://katex.org/docs/supported.html)
