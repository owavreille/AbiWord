#!/usr/bin/env python3
"""Automated CLI benchmark for AbiWord on a large (100+ page) document.

Generates a deterministic multi-section .abw document (headings, rich styled
paragraphs, and multi-row tables), converts it to PDF/DOCX/ODT/RTF via the
AbiWord CLI, validates each output (including PDF page count >= 100), and
enforces optional latency budgets to catch performance regressions in CI.
"""

from __future__ import annotations

import argparse
import json
import os
import re
import shlex
import subprocess
import sys
import tempfile
import time
import xml.etree.ElementTree as ET
import zipfile
import zlib
from pathlib import Path

LOREM_A = (
    "AbiWord est un traitement de texte libre et multiplateforme conçu pour "
    "rester rapide et léger sur des documents volumineux comportant plusieurs "
    "centaines de pages, des styles hiérarchiques et des tableaux structurés. "
)
LOREM_B = (
    "Ce paragraphe de référence mesure le coût réel de la lecture XML, de la "
    "mise en page complète, du découpage de lignes et de l'exportation vers "
    "les formats bureautiques standards sans dépendre d'un fichier externe. "
)


def generate_large_abw(path: Path, chapters: int, paras_per_chapter: int) -> None:
    parts: list[str] = [
        '<?xml version="1.0" encoding="UTF-8"?>\n',
        '<abiword template="false" styles="unlocked" fileformat="1.1" '
        'version="3.1.0" xml:space="preserve">\n',
        "<styles>\n",
        '<s type="P" name="Normal" basedon="" followedby="Current Settings" '
        'props="font-family:Times New Roman; font-size:12pt; '
        'margin-top:0pt; margin-bottom:6pt; line-height:1.15"/>\n',
        '<s type="P" name="Heading 1" basedon="Normal" followedby="Normal" '
        'props="font-family:Arial; font-size:16pt; font-weight:bold; '
        'margin-top:12pt; margin-bottom:6pt; keep-with-next:1"/>\n',
        '<s type="P" name="Heading 2" basedon="Normal" followedby="Normal" '
        'props="font-family:Arial; font-size:13pt; font-weight:bold; '
        'margin-top:8pt; margin-bottom:4pt; keep-with-next:1"/>\n',
        "</styles>\n",
        '<pagesize pagetype="A4" orientation="portrait" width="210.000000" '
        'height="297.000000" units="mm" page-scale="1.000000"/>\n',
        "<section>\n",
    ]

    for ch in range(1, chapters + 1):
        parts.append(
            f'<p style="Heading 1"><c>Chapitre {ch} — Banc d\'essai de performance</c></p>\n'
        )
        for p_idx in range(1, paras_per_chapter + 1):
            if p_idx == 1:
                parts.append(
                    f'<p style="Heading 2"><c>Section {ch}.{p_idx} : mise en page et pagination</c></p>\n'
                )
            parts.append(
                f'<p style="Normal">'
                f'<c props="font-weight:bold">Paragraphe {ch}.{p_idx} : </c>'
                f"<c>{LOREM_A * 3}</c>"
                f'<c props="font-style:italic">{LOREM_B * 2}</c>'
                f"</p>\n"
            )

        # Add a structured 4x3 table in every second chapter to exercise table layout
        if ch % 2 == 0:
            parts.append("<table>\n")
            for row in range(4):
                for col in range(3):
                    cell_text = (
                        f"Entête {col + 1}"
                        if row == 0
                        else f"Chapitre {ch} — Ligne {row}, Colonne {col + 1} (valeur {ch * 10 + row})"
                    )
                    weight = ' props="font-weight:bold"' if row == 0 else ""
                    parts.append(
                        f'<cell props="left-attach:{col}; right-attach:{col + 1}; '
                        f'top-attach:{row}; bot-attach:{row + 1}">'
                        f'<p style="Normal"><c{weight}>{cell_text}</c></p></cell>\n'
                    )
            parts.append("</table>\n")

    parts.append("</section>\n</abiword>\n")
    path.write_text("".join(parts), encoding="utf-8")


def count_pdf_pages(data: bytes) -> int:
    """Count PDF pages across both raw objects and FlateDecode /ObjStm streams."""
    chunks = [data]
    for m in re.finditer(rb"stream\r?\n(.*?)\r?\n?endstream", data, re.DOTALL):
        body = m.group(1)
        try:
            chunks.append(zlib.decompress(body))
        except zlib.error:
            pass

    leaf_pages = sum(
        len(re.findall(rb"/Type\s*/Page(?![sA-Za-z])", chunk)) for chunk in chunks
    )
    if leaf_pages > 0:
        return leaf_pages

    declared = 0
    for chunk in chunks:
        for m in re.finditer(rb"/Type\s*/Pages\b[^>]*/Count\s+(\d+)", chunk, re.DOTALL):
            declared = max(declared, int(m.group(1)))
        for m in re.finditer(rb"/Count\s+(\d+)[^>]*/Type\s*/Pages\b", chunk, re.DOTALL):
            declared = max(declared, int(m.group(1)))
    return declared


def validate_output(fmt: str, out_path: Path, min_pages: int) -> dict[str, object]:
    if not out_path.is_file() or out_path.stat().st_size == 0:
        raise RuntimeError(f"Output file missing or empty: {out_path}")

    info: dict[str, object] = {"size_bytes": out_path.stat().st_size}

    if fmt == "pdf":
        data = out_path.read_bytes()
        if not data.startswith(b"%PDF-"):
            raise RuntimeError(f"{out_path} does not start with %PDF-")
        pages = count_pdf_pages(data)
        info["pages"] = pages
        if pages < min_pages:
            raise RuntimeError(
                f"Expected at least {min_pages} PDF pages for large benchmark, got {pages}"
            )
    elif fmt in ("docx", "odt"):
        xml_count = 0
        with zipfile.ZipFile(out_path) as zf:
            for name in zf.namelist():
                if name.endswith((".xml", ".rels")):
                    ET.fromstring(zf.read(name))
                    xml_count += 1
        if xml_count == 0:
            raise RuntimeError(f"No XML parts found inside {out_path}")
        info["xml_parts"] = xml_count
    elif fmt == "rtf":
        head = out_path.read_bytes()[:16]
        if not head.startswith(b"{\\rtf"):
            raise RuntimeError(f"{out_path} does not start with {{\\rtf")

    return info


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Run automated CLI conversion benchmark on a 100+ page AbiWord document."
    )
    parser.add_argument(
        "--abiword",
        required=True,
        help="Path to AbiWord executable",
    )
    parser.add_argument(
        "--wrapper",
        default="",
        help="Optional command prefix (e.g. 'xvfb-run -a')",
    )
    parser.add_argument(
        "--formats",
        default="pdf,docx,odt,rtf",
        help="Comma-separated output formats to benchmark (default: pdf,docx,odt,rtf)",
    )
    parser.add_argument(
        "--chapters",
        type=int,
        default=70,
        help="Number of chapters to generate (default: 70 -> ~115-125 A4 pages)",
    )
    parser.add_argument(
        "--paras-per-chapter",
        type=int,
        default=5,
        help="Paragraphs per chapter (default: 5)",
    )
    parser.add_argument(
        "--min-pages",
        type=int,
        default=100,
        help="Minimum required PDF page count (default: 100)",
    )
    parser.add_argument(
        "--max-total",
        type=float,
        default=0.0,
        help="Optional maximum total elapsed seconds (0 disables threshold)",
    )
    parser.add_argument(
        "--max-per-format",
        type=float,
        default=0.0,
        help="Optional maximum elapsed seconds per format (0 disables threshold)",
    )
    parser.add_argument(
        "--json",
        dest="json_path",
        default="",
        help="Optional path to write JSON benchmark report",
    )
    args = parser.parse_args()

    formats = [f.strip().lower() for f in args.formats.split(",") if f.strip()]
    wrapper_cmd = shlex.split(args.wrapper) if args.wrapper else []

    with tempfile.TemporaryDirectory(prefix="abiword-bench-") as tmpdir:
        tmp = Path(tmpdir)
        src = tmp / "benchmark_100p.abw"
        generate_large_abw(src, args.chapters, args.paras_per_chapter)
        src_kb = src.stat().st_size / 1024.0
        print(
            f"Generated {src.name} ({src_kb:.1f} KiB, {args.chapters} chapters x "
            f"{args.paras_per_chapter} paragraphs)"
        )

        results: list[dict[str, object]] = []
        total_elapsed = 0.0
        budget_failures: list[str] = []

        for fmt in formats:
            out = tmp / f"benchmark_100p.{fmt}"
            cmd = wrapper_cmd + [
                args.abiword,
                f"--to={fmt}",
                f"--to-name={out}",
                str(src),
            ]
            t0 = time.perf_counter()
            proc = subprocess.run(
                cmd,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                check=False,
            )
            elapsed = time.perf_counter() - t0
            if proc.returncode != 0:
                print(
                    f"FAIL [{fmt}]: exit code {proc.returncode}\n"
                    f"stdout:\n{proc.stdout}\nstderr:\n{proc.stderr}",
                    file=sys.stderr,
                )
                return 1

            info = validate_output(fmt, out, args.min_pages)
            total_elapsed += elapsed
            entry: dict[str, object] = {
                "format": fmt,
                "elapsed_s": round(elapsed, 3),
                **info,
            }
            results.append(entry)

            extra = ""
            if "pages" in info:
                extra = f", {info['pages']} pages"
            elif "xml_parts" in info:
                extra = f", {info['xml_parts']} XML parts"
            size_kb = int(info["size_bytes"]) / 1024.0
            print(f"  {fmt.upper():4s}  {elapsed:6.3f}s  ({size_kb:7.1f} KiB{extra})")

            if args.max_per_format > 0 and elapsed > args.max_per_format:
                budget_failures.append(
                    f"{fmt} took {elapsed:.3f}s > budget {args.max_per_format:.3f}s"
                )

        print(f"TOTAL  {total_elapsed:6.3f}s")

        if args.max_total > 0 and total_elapsed > args.max_total:
            budget_failures.append(
                f"total took {total_elapsed:.3f}s > budget {args.max_total:.3f}s"
            )

        report = {
            "abiword": args.abiword,
            "source_bytes": src.stat().st_size,
            "chapters": args.chapters,
            "paras_per_chapter": args.paras_per_chapter,
            "total_elapsed_s": round(total_elapsed, 3),
            "results": results,
        }
        if args.json_path:
            Path(args.json_path).write_text(
                json.dumps(report, indent=2) + "\n", encoding="utf-8"
            )

        if budget_failures:
            for msg in budget_failures:
                print(f"PERF BUDGET EXCEEDED: {msg}", file=sys.stderr)
            return 2

    return 0


if __name__ == "__main__":
    sys.exit(main())
