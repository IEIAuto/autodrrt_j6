#!/usr/bin/env python3
"""Build a searchable index and text extracts for bundled PTQ HTML docs."""

from __future__ import annotations

import argparse
import re
from html.parser import HTMLParser
from pathlib import Path


KEYWORDS = [
    "hb_compile",
    "hb_verifier",
    "HBRuntime",
    "calibration",
    "calibration_type",
    "quant_config",
    "max_percentile",
    "int16",
    "float16",
    "混合精度",
    "精度",
    "性能",
    "校准",
    "量化",
    "一致性",
    "余弦",
    "cosine",
    "debug",
]


class TextExtractor(HTMLParser):
    def __init__(self) -> None:
        super().__init__(convert_charrefs=True)
        self.parts: list[str] = []
        self.headings: list[tuple[str, str]] = []
        self._tag_stack: list[str] = []
        self._heading_level: str | None = None
        self._heading_parts: list[str] = []

    def handle_starttag(self, tag: str, attrs) -> None:
        self._tag_stack.append(tag)
        if tag in {"h1", "h2", "h3", "h4"}:
            self._heading_level = tag
            self._heading_parts = []
        if tag in {"p", "div", "section", "tr", "li", "br", "pre", "code", "h1", "h2", "h3", "h4"}:
            self.parts.append("\n")

    def handle_endtag(self, tag: str) -> None:
        if tag in {"h1", "h2", "h3", "h4"} and self._heading_level == tag:
            text = clean_text("".join(self._heading_parts))
            if text:
                self.headings.append((tag, text))
            self._heading_level = None
            self._heading_parts = []
        if tag in {"p", "div", "section", "tr", "li", "pre", "code", "h1", "h2", "h3", "h4"}:
            self.parts.append("\n")
        if self._tag_stack:
            self._tag_stack.pop()

    def handle_data(self, data: str) -> None:
        if not data:
            return
        self.parts.append(data)
        if self._heading_level is not None:
            self._heading_parts.append(data)

    @property
    def text(self) -> str:
        return clean_text("\n".join(self.parts), preserve_lines=True)


def clean_text(text: str, preserve_lines: bool = False) -> str:
    text = text.replace("\xa0", " ")
    if preserve_lines:
        lines = []
        for raw in text.splitlines():
            line = re.sub(r"\s+", " ", raw).strip()
            if line:
                lines.append(line)
        return "\n".join(lines)
    return re.sub(r"\s+", " ", text).strip()


def title_from_html(raw: str, fallback: str) -> str:
    match = re.search(r"<title[^>]*>(.*?)</title>", raw, re.I | re.S)
    if not match:
        return fallback
    title = clean_text(re.sub(r"<[^>]+>", "", match.group(1)))
    title = title.replace(" - Horizon OpenExplorer", "")
    return title or fallback


def content_html(raw: str) -> str:
    """Return the main Rspress document HTML when it can be located."""
    start = raw.find('<div class="rspress-doc"')
    if start < 0:
        return raw
    body_start = raw.find(">", start)
    if body_start < 0:
        return raw[start:]
    end_markers = [
        '<div class="rspress-doc-footer"',
        '<div class="aside-container',
        "<!--/$-->",
    ]
    ends = [raw.find(marker, body_start) for marker in end_markers]
    ends = [pos for pos in ends if pos > body_start]
    body_end = min(ends) if ends else len(raw)
    return raw[body_start + 1 : body_end]


def keyword_hits(text: str) -> list[str]:
    lower = text.lower()
    hits = []
    for keyword in KEYWORDS:
        needle = keyword.lower()
        if needle in lower:
            hits.append(keyword)
    return hits


def safe_text_name(relative: Path) -> str:
    return "__".join(relative.with_suffix("").parts) + ".txt"


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--html-root", type=Path, required=True)
    parser.add_argument("--text-root", type=Path, required=True)
    parser.add_argument("--index", type=Path, required=True)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    html_root = args.html_root.resolve()
    text_root = args.text_root.resolve()
    text_root.mkdir(parents=True, exist_ok=True)
    args.index.parent.mkdir(parents=True, exist_ok=True)

    pages = []
    for path in sorted(html_root.rglob("*.html")):
        rel = path.relative_to(html_root)
        raw = path.read_text(encoding="utf-8", errors="replace")
        main_raw = content_html(raw)
        parser = TextExtractor()
        parser.feed(main_raw)
        text = parser.text
        title = title_from_html(raw, rel.as_posix())
        text_path = text_root / safe_text_name(rel)
        text_path.write_text(text + "\n", encoding="utf-8")
        pages.append(
            {
                "rel": rel.as_posix(),
                "title": title,
                "text_file": text_path.relative_to(args.index.parent).as_posix(),
                "headings": parser.headings,
                "keywords": keyword_hits(text),
                "chars": len(text),
            }
        )

    lines = [
        "# PTQ Docs Index",
        "",
        f"HTML root: `{html_root}`",
        f"Text extracts: `{text_root}`",
        f"Pages: {len(pages)}",
        "",
        "Use the text extracts for fast `rg` search and open the HTML snapshot only when structure or tables are needed.",
        "",
        "```bash",
        f"rg -n \"quant_config|calibration_type|hb_verifier|int16|精度|性能\" {text_root}",
        "```",
        "",
        "## Pages",
        "",
    ]

    for page in pages:
        lines.append(f"### {page['title']}")
        lines.append("")
        lines.append(f"- HTML: `ptq-docs-full/{page['rel']}`")
        lines.append(f"- Text: `{page['text_file']}`")
        lines.append(f"- Characters: {page['chars']}")
        if page["keywords"]:
            lines.append(f"- Keywords: {', '.join(page['keywords'])}")
        if page["headings"]:
            lines.append("- Headings:")
            for level, heading in page["headings"][:30]:
                indent = "  " if level in {"h3", "h4"} else ""
                lines.append(f"  - {indent}{heading}")
        lines.append("")

    args.index.write_text("\n".join(lines), encoding="utf-8")
    print(f"indexed {len(pages)} pages")
    print(args.index)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
