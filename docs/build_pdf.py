#!/usr/bin/env python3
"""Converts the Markdown documentation in docs/ to PDF.

Markdown -> HTML (python-markdown) -> PDF (headless Chromium-based browser).

Requirements: `pip install markdown` and a Chromium-based browser
(chromium, google-chrome or brave; override with the BROWSER env variable).

Usage:  python3 docs/build_pdf.py            # all documents
        python3 docs/build_pdf.py <file.md>  # one document
"""

import html
import os
import pathlib
import shutil
import subprocess
import sys
import tempfile

import markdown

DOCS = pathlib.Path(__file__).resolve().parent
DEFAULT_DOCUMENTS = ["korisnicki-prirucnik.md", "dokumentacija-koda.md"]

CSS = """
@page { size: A4; margin: 18mm 16mm 20mm 16mm;
        @bottom-center { content: counter(page) " / " counter(pages);
                         font: 8.5pt 'Noto Sans', 'DejaVu Sans', sans-serif; color: #777; } }
html { font: 10pt/1.5 'Noto Sans', 'DejaVu Sans', sans-serif; color: #1d2327; }
body { margin: 0; }
h1 { font-size: 22pt; color: #263238; border-bottom: 3px solid #009688;
     padding-bottom: 6px; margin: 0 0 4px 0; }
h1 + p em { color: #607d8b; }
h2 { font-size: 14pt; color: #263238; margin: 22px 0 8px; border-bottom: 1px solid #cfd8dc;
     padding-bottom: 3px; break-after: avoid; }
h3 { font-size: 11.5pt; color: #37474f; margin: 16px 0 6px; break-after: avoid; }
p, li { orphans: 3; widows: 3; }
hr { border: none; border-top: 1px solid #cfd8dc; margin: 14px 0; }
code { font-family: 'Noto Sans Mono', 'DejaVu Sans Mono', monospace; font-size: 8.8pt;
       background: #eceff1; padding: 1px 4px; border-radius: 3px; }
pre { background: #f5f7f8; border: 1px solid #dfe5e8; border-radius: 4px; padding: 8px 10px;
      font-size: 8.3pt; line-height: 1.35; overflow: hidden; white-space: pre-wrap;
      break-inside: avoid; }
pre code { background: none; padding: 0; font-size: inherit; }
table { border-collapse: collapse; width: 100%; margin: 8px 0 12px; font-size: 9pt;
        break-inside: avoid; }
th { background: #e0f2f1; color: #004d40; text-align: left; }
th, td { border: 1px solid #cfd8dc; padding: 4px 7px; vertical-align: top; }
tr:nth-child(even) td { background: #fafbfb; }
blockquote { margin: 10px 0; padding: 6px 12px; background: #fff8e1;
             border-left: 4px solid #ffb300; break-inside: avoid; }
blockquote p { margin: 2px 0; }
img.phone { width: 38%; margin: 6px 2% 10px 0; border: 1px solid #cfd8dc; border-radius: 10px;
            vertical-align: top; }
p:has(> img.phone) { text-align: center; break-inside: avoid; }
"""


def find_browser():
    candidates = [os.environ.get("BROWSER"), "chromium", "google-chrome", "brave"]
    for name in candidates:
        if name and shutil.which(name):
            return shutil.which(name)
    sys.exit("No Chromium-based browser found (set BROWSER=/path/to/chrome).")


def build(md_path: pathlib.Path, browser: str) -> pathlib.Path:
    text = md_path.read_text(encoding="utf-8")
    body = markdown.markdown(text, extensions=["tables", "fenced_code", "attr_list", "sane_lists"])
    title = text.splitlines()[0].lstrip("# ").strip()
    page = (f"<!doctype html><html lang='hr'><head><meta charset='utf-8'>"
            f"<title>{html.escape(title)}</title><style>{CSS}</style></head>"
            f"<body>{body}</body></html>")

    pdf_path = md_path.with_suffix(".pdf")
    # The HTML must live in docs/ so the relative image paths resolve.
    with tempfile.NamedTemporaryFile("w", suffix=".html", dir=DOCS, delete=False,
                                     encoding="utf-8") as tmp:
        tmp.write(page)
        html_path = pathlib.Path(tmp.name)
    try:
        subprocess.run([browser, "--headless=new", "--disable-gpu", "--no-pdf-header-footer",
                        f"--print-to-pdf={pdf_path}", html_path.as_uri()],
                       check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL,
                       timeout=120)
    finally:
        html_path.unlink(missing_ok=True)
    return pdf_path


def main():
    browser = find_browser()
    names = sys.argv[1:] or DEFAULT_DOCUMENTS
    for name in names:
        md_path = (DOCS / name) if not os.path.isabs(name) else pathlib.Path(name)
        print("PDF:", build(md_path, browser))


if __name__ == "__main__":
    main()
