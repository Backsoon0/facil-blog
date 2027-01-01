#!/usr/bin/env python3
"""Zero-dependency CSS and JS minifier for facil-blog static assets.

Reads readable source files under public/css and public/js and emits
sibling *.min.css and *.min.js files. Verified with `node --check` when available.
"""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent


def minify_css(src: str) -> str:
    """Safe CSS minifier preserving strings, url(...), and calc()/color-mix() spacing."""
    out: list[str] = []
    i = 0
    n = len(src)

    while i < n:
        ch = src[i]
        # Preserve quoted strings verbatim
        if ch in ("'", '"'):
            quote = ch
            j = i + 1
            while j < n:
                if src[j] == "\\" and j + 1 < n:
                    j += 2
                    continue
                if src[j] == quote:
                    j += 1
                    break
                j += 1
            out.append(src[i:j])
            i = j
            continue

        # Strip /* ... */ comments
        if ch == "/" and i + 1 < n and src[i + 1] == "*":
            end = src.find("*/", i + 2)
            i = n if end == -1 else end + 2
            continue

        # Collapse runs of whitespace to single space
        if ch.isspace():
            j = i + 1
            while j < n and src[j].isspace():
                j += 1
            if out and out[-1] != " ":
                out.append(" ")
            i = j
            continue

        out.append(ch)
        i += 1

    css = "".join(out).strip()

    # Remove spaces around safe CSS structural tokens, outside quoted strings.
    tokens = re.split(r"""("(?:\\.|[^"\\])*"|'(?:\\.|[^'\\])*')""", css)
    for idx in range(0, len(tokens), 2):
        seg = tokens[idx]
        # Preserve spaces around + and - inside calc() by NOT stripping around +/- globally
        seg = re.sub(r"\s*([{}:;,>~])\s*", r"\1", seg)
        # Keep space after `and`/`not`/`or` before `(` in @media/@supports (never in `:not(`)
        seg = re.sub(r"(?<!:)\b(and|not|or)\(", r"\1 (", seg)
        # Remove trailing semicolon before closing brace
        seg = seg.replace(";}", "}")
        tokens[idx] = seg

    return "".join(tokens).strip() + "\n"


# Keywords after which `/` starts a regex literal rather than division
_REGEX_PREV_KEYWORDS = {
    "return",
    "case",
    "throw",
    "in",
    "of",
    "typeof",
    "void",
    "delete",
    "do",
    "else",
    "new",
    "yield",
    "await",
}
_REGEX_PREV_PUNCT = {
    "(", "=", ",", ":", "[", "!", "&", "|", "?", "{", "}", ";", "+", "-", "*",
    "%", "^", "~", "<", ">", "&&", "||", "??", "==", "!=", "===", "!==",
    "<=", ">=", "=>", "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=",
}


def minify_js(src: str) -> str:
    """Safe lexer-based JS minifier preserving strings, templates, regexes, and ASI."""
    n = len(src)
    i = 0
    tokens: list[tuple[str, str]] = []  # (kind, text)
    # Track last non-whitespace/comment token to disambiguate regex vs division
    prev_kind = "punct"
    prev_val = ";"

    while i < n:
        ch = src[i]

        # Line comment
        if ch == "/" and i + 1 < n and src[i + 1] == "/":
            nl = src.find("\n", i + 2)
            i = n if nl == -1 else nl
            continue

        # Block comment
        if ch == "/" and i + 1 < n and src[i + 1] == "*":
            end = src.find("*/", i + 2)
            had_nl = "\n" in src[i : (n if end == -1 else end)]
            i = n if end == -1 else end + 2
            if had_nl:
                tokens.append(("nl", "\n"))
            continue

        # Newlines
        if ch in ("\n", "\r"):
            j = i + 1
            while j < n and src[j] in (" ", "\t", "\r", "\n"):
                j += 1
            tokens.append(("nl", "\n"))
            i = j
            continue

        # Horizontal whitespace
        if ch in (" ", "\t"):
            j = i + 1
            while j < n and src[j] in (" ", "\t"):
                j += 1
            tokens.append(("ws", " "))
            i = j
            continue

        # Single or double quoted string
        if ch in ("'", '"'):
            quote = ch
            j = i + 1
            while j < n:
                if src[j] == "\\" and j + 1 < n:
                    j += 2
                    continue
                if src[j] == quote:
                    j += 1
                    break
                j += 1
            val = src[i:j]
            tokens.append(("str", val))
            prev_kind, prev_val = "str", val
            i = j
            continue

        # Template literal (preserves full literal verbatim)
        if ch == "`":
            j = i + 1
            while j < n:
                if src[j] == "\\" and j + 1 < n:
                    j += 2
                    continue
                if src[j] == "`":
                    j += 1
                    break
                j += 1
            val = src[i:j]
            tokens.append(("str", val))
            prev_kind, prev_val = "str", val
            i = j
            continue

        # Regex literal vs division operator
        if ch == "/":
            is_regex = (
                (prev_kind == "punct" and prev_val in _REGEX_PREV_PUNCT)
                or (prev_kind == "id" and prev_val in _REGEX_PREV_KEYWORDS)
            )
            if is_regex:
                j = i + 1
                in_class = False
                while j < n:
                    c = src[j]
                    if c == "\\" and j + 1 < n:
                        j += 2
                        continue
                    if c == "[":
                        in_class = True
                    elif c == "]":
                        in_class = False
                    elif c == "/" and not in_class:
                        j += 1
                        while j < n and src[j].isalpha():
                            j += 1
                        break
                    j += 1
                val = src[i:j]
                tokens.append(("regex", val))
                prev_kind, prev_val = "regex", val
                i = j
                continue

        # Identifier / keyword / number
        if ch.isalnum() or ch in ("_", "$"):
            j = i + 1
            while j < n and (src[j].isalnum() or src[j] in ("_", "$")):
                j += 1
            val = src[i:j]
            tokens.append(("id", val))
            prev_kind, prev_val = "id", val
            i = j
            continue

        # Multi-character operators
        matched_op = None
        for op in ("===", "!==", ">>>", ">>=", "<<=", "**=", "&&=", "||=", "??="):
            if src.startswith(op, i):
                matched_op = op
                break
        if not matched_op:
            for op in (
                "==", "!=", "<=", ">=", "&&", "||", "??", "=>", "++", "--",
                "+=", "-=", "*=", "/=", "%=", "&=", "|=", "^=", "<<", ">>", "**", "?.",
            ):
                if src.startswith(op, i):
                    matched_op = op
                    break
        if matched_op:
            tokens.append(("punct", matched_op))
            prev_kind, prev_val = "punct", matched_op
            i += len(matched_op)
            continue

        tokens.append(("punct", ch))
        prev_kind, prev_val = "punct", ch
        i += 1

    # Reassemble compactly while preserving necessary spaces and ASI newlines
    def is_word(kind: str) -> bool:
        return kind in ("id",)

    out: list[str] = []
    last_sig_kind = ""
    last_sig_val = ""
    pending_ws = ""

    for kind, val in tokens:
        if kind == "ws":
            if not pending_ws:
                pending_ws = " "
            continue
        if kind == "nl":
            pending_ws = "\n"
            continue

        if out:
            if pending_ws == "\n":
                # Keep newline unless previous token clearly continues or ends a statement
                safe_no_nl = (
                    (last_sig_kind == "punct" and last_sig_val in "{};,(?:+-*/%&|^!=<>")
                    or (kind == "punct" and val in "},;):")
                )
                if not safe_no_nl:
                    out.append("\n")
                elif is_word(last_sig_kind) and is_word(kind):
                    out.append(" ")
            elif pending_ws == " ":
                # Only emit space when needed to avoid token merging
                need_space = (
                    (is_word(last_sig_kind) and is_word(kind))
                    or (last_sig_val in ("+", "-") and val.startswith(last_sig_val))
                    or (last_sig_val == "/" and val.startswith("/"))
                    or (last_sig_kind == "id" and last_sig_val == "return" and kind in ("str", "regex"))
                )
                if need_space:
                    out.append(" ")

        out.append(val)
        last_sig_kind = kind
        last_sig_val = val
        pending_ws = ""

    return "".join(out).strip() + "\n"


def main() -> int:
    css_targets = [
        ("public/css/fonts.css", "public/css/fonts.min.css"),
        ("public/css/global.css", "public/css/global.min.css"),
        ("public/css/post.css", "public/css/post.min.css"),
    ]
    js_targets = [
        ("public/js/chiri.js", "public/js/chiri.min.js"),
        ("public/js/post.js", "public/js/post.min.js"),
        ("public/js/lightbox.js", "public/js/lightbox.min.js"),
        ("public/js/embeds.js", "public/js/embeds.min.js"),
        ("public/js/footnotes.js", "public/js/footnotes.min.js"),
        ("public/js/widgets.js", "public/js/widgets.min.js"),
        ("public/js/search.js", "public/js/search.min.js"),
        ("public/js/hmr.js", "public/js/hmr.min.js"),
    ]

    for src_rel, dst_rel in css_targets:
        src_p = ROOT / src_rel
        dst_p = ROOT / dst_rel
        raw = src_p.read_text(encoding="utf-8")
        minified = minify_css(raw)
        dst_p.write_text(minified, encoding="utf-8", newline="\n")
        saved = 100.0 * (1.0 - len(minified.encode("utf-8")) / len(raw.encode("utf-8")))
        print(f"[CSS] {src_rel} ({len(raw.encode()):,} B) -> {dst_rel} ({len(minified.encode()):,} B, -{saved:.1f}%)")

    node = shutil.which("node")
    for src_rel, dst_rel in js_targets:
        src_p = ROOT / src_rel
        dst_p = ROOT / dst_rel
        raw = src_p.read_text(encoding="utf-8")
        minified = minify_js(raw)
        dst_p.write_text(minified, encoding="utf-8", newline="\n")
        if node:
            res = subprocess.run([node, "--check", str(dst_p)], capture_output=True, text=True)
            if res.returncode != 0:
                print(f"[ERR] JS syntax check failed for {dst_rel}:\n{res.stderr}", file=sys.stderr)
                return 1
        saved = 100.0 * (1.0 - len(minified.encode("utf-8")) / len(raw.encode("utf-8")))
        print(f"[JS]  {src_rel} ({len(raw.encode()):,} B) -> {dst_rel} ({len(minified.encode()):,} B, -{saved:.1f}%)")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
