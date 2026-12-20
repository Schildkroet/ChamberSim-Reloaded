#!/usr/bin/env python3
"""Turns the Reload Swiss loading data guide (PDF, DE/EN) into fit samples (CSV), like rs_extract.py (which reads the web page).

    rs_pdf_extract.py guide.pdf [-o rs_pdf_samples.csv]

Reads `pdftotext -tsv` (word coordinates): the tables of the guide have fixed columns for cartridge, bullet (mass, type, maker),
case maker, primer, powder, the start and maximum load (charge g, velocity V5, pressure, filling ratio), the energy E5, the test
barrel (mm, twist) and the cartridge length. Missing cells stay empty, so rows without start load or pressures parse correctly.
Start and maximum load become two samples (kind start / max) with their provenance columns (fill_pct, e5_J, case_maker, primer,
primer_type, source, source_ref, page, extracted). Cartridges and bullets are matched as in rs_extract.py.
"""
import argparse
import collections
import csv
import re
import subprocess
import sys
from datetime import date
from pathlib import Path

from samples_common import IN, Records, rs_powder, text_or_empty  # noqa: E402
from primers import classify as primer_type  # noqa: E402

UNIT_WORDS = {"g", "gr", "m/s", "bar", "%", "J"}
UNIT_LAYOUTS = {
    ("g", "gr", "m/s", "bar", "%", "g", "gr", "m/s", "bar", "%", "J"):
        ["start_g", "start_gr", "start_v", "start_p", "start_fill", "max_g", "max_gr", "max_v", "max_p", "max_fill", "e5"],
    ("g", "gr", "m/s", "bar", "g", "gr", "m/s", "bar", "J"):
        ["start_g", "start_gr", "start_v", "start_p", "max_g", "max_gr", "max_v", "max_p", "e5"],
}
FIELDS = ["powder", "caliber", "pmax_bar", "bullet", "bullet_gr", "bullet_dia_mm", "bullet_len_mm", "len_source", "tail_type",
          "col_mm", "barrel_mm", "twist_mm", "kind", "charge_g", "velocity_ms", "pressure_bar", "fill_pct", "e5_J", "case_maker",
          "primer", "primer_type", "source", "source_ref", "page", "extracted"]
RS_RE = re.compile(r"RS\d\d")


def read_pages(pdf: Path) -> dict[int, list[tuple[float, float, float, str]]]:
    """page -> [(left, top, width, text)] of the words of `pdftotext -tsv`."""
    out = subprocess.run(["pdftotext", "-tsv", str(pdf), "-"], capture_output=True, text=True, check=True).stdout
    pages: dict[int, list[tuple[float, float, float, str]]] = collections.defaultdict(list)
    for line in out.splitlines():
        r = line.split("\t")
        if len(r) >= 12 and r[0] == "5":
            pages[int(r[1])].append((float(r[6]), float(r[7]), float(r[8]), r[11]))
    return pages


def fnum(text: str) -> float:
    try:
        return float(str(text).replace(",", "."))
    except ValueError:
        return 0.0


def anchors(words: list[tuple[float, float, float, str]]):
    """The x position of every column of the page's table, or None when the page has no load table."""
    def find(*names: str, choose: str = "first"):
        cand = [(x, y) for x, y, _, t in words if t in names]
        if not cand:
            return None
        if choose == "minx":
            return min(cand)[0]
        if choose == "maxy":
            return max(cand, key=lambda c: c[1])[0]
        return cand[0][0]

    a = {"cartridge": find("Kaliber", "Calibre"), "mass": find("Masse", "Mass"),
         "btype": find("Typ", "Type", choose="minx"), "maker": find("Hersteller", "Producer", choose="minx"),
         "case": find("Hülse", "Case"), "primer": find("Zündhütchen", "Primer"), "powder": find("Pulver", "Propellant")}
    if any(a[k] is None for k in ("cartridge", "mass", "btype", "maker", "case", "primer", "powder")):
        return None
    head_y = min(y for x, y, _, t in words if t in ("Kaliber", "Calibre", "Masse", "Mass"))
    units = sorted((x, t) for x, y, _, t in words if t in UNIT_WORDS and head_y < y < head_y + 45 and x > a["powder"] - 5)
    names = UNIT_LAYOUTS.get(tuple(t for x, t in units))
    if not names:
        return None
    for name, (x, _) in zip(names, units):
        a[name] = x
    a["barrel"] = find("Lauf", "Barrel", choose="maxy")
    a["col"] = find("Länge", "C.O.L.", "Patrone")
    a["notes"] = find("Notizen", "Notes", "Info")
    return a


def load_rows(words: list[tuple[float, float, float, str]], a: dict[str, float | None]):
    """[column -> text] of every load row on the page: words of a visual line are grouped into fields, each field goes to the
    column whose header is closest to the field's centre. A cell that wraps onto a second line (bullet type, primer) is joined
    with that line when it lies within 12 points and holds no row of its own."""
    by_top: dict[float, list[tuple[float, float, str]]] = collections.defaultdict(list)
    for x, y, w, t in words:
        by_top[round(y, 1)].append((x, w, t))
    lines: list[tuple[float, dict[str, list[str]], bool]] = []
    for top in sorted(by_top):
        line = sorted(by_top[top])
        fields: list[list] = []
        for x, w, t in line:
            if fields and x - fields[-1][1] <= 12:
                fields[-1][1] = max(fields[-1][1], x + w)
                fields[-1][2].append(t)
            else:
                fields.append([x, x + w, [t]])
        cells: dict[str, list[str]] = collections.defaultdict(list)
        for start, end, text in fields:
            column = min(a, key=lambda k: abs(a[k] - (start + end) / 2.0) if a[k] is not None else 1e9)
            cells[column].append(" ".join(text))
        lines.append((top, cells, any(RS_RE.fullmatch(t) for _, _, t in line)))
    for i, (top, cells, load) in enumerate(lines):
        if not load:
            continue
        merged = {k: list(v) for k, v in cells.items()}
        for step in (-1, 1):
            j = i + step
            while 0 <= j < len(lines) and not lines[j][2] and abs(lines[j][0] - top) <= 12:
                for k, v in lines[j][1].items():
                    merged[k] = (v + merged.get(k, [])) if step < 0 else (merged.get(k, []) + v)
                j += step
        yield {k: v[0] if k.startswith(("start_", "max_", "e5")) else " ".join(v) for k, v in merged.items()}


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("pdf", type=Path)
    ap.add_argument("-o", "--output", type=Path, default=Path("rs_pdf_samples.csv"))
    ap.add_argument("--data", type=Path, default=Path(__file__).resolve().parents[3] / "data")
    args = ap.parse_args()
    records = Records(args.data)
    pages = read_pages(args.pdf)
    out, miss, skipped = [], {}, 0
    today = date.today().isoformat()
    for page, words in sorted(pages.items()):
        a = anchors(words)
        if not a:
            continue
        for row in load_rows(words, a):
            name = row.get("cartridge", "").strip()
            grains = fnum(row.get("mass", ""))
            barrel_s = row.get("barrel", "")
            barrel = re.match(r"\s*(\d+(?:[.,]\d+)?)", barrel_s)
            twist = re.search(r"1\s*:\s*([\d.,]+)", barrel_s)
            col = fnum(row.get("col", ""))
            powder = rs_powder(row.get("powder", ""))
            if not (name and grains and barrel and col and powder):
                skipped += 1
                continue
            cal = records.caliber(name)
            if not cal:
                miss[name] = miss.get(name, 0) + 1
                continue
            dia = cal.get("G1") or 0
            if not dia:
                skipped += 1
                continue
            btype, maker = row.get("btype", "").strip(), row.get("maker", "").strip()
            length, len_source, tail = records.bullet(maker, btype, grains, dia)
            primer = text_or_empty(row.get("primer", ""))
            common = {"powder": powder, "caliber": cal["cipname"], "pmax_bar": cal.get("Pmax", ""),
                      "bullet": f"{maker} {btype}".strip(), "bullet_gr": grains, "bullet_dia_mm": dia,
                      "bullet_len_mm": f"{length:.2f}", "len_source": len_source, "tail_type": tail, "col_mm": col,
                      "barrel_mm": fnum(barrel[1]), "twist_mm": f"{fnum(twist[1]) * IN:.0f}" if twist else "",
                      "case_maker": text_or_empty(row.get("case", "")), "primer": primer, "primer_type": primer_type(primer) or "",
                      "source": "rs_pdf", "source_ref": args.pdf.name, "page": page, "extracted": today}
            for kind, g, v, p, fill, e5 in (
                ("start", row.get("start_g", ""), row.get("start_v", ""), row.get("start_p", ""), row.get("start_fill", ""), ""),
                ("max", row.get("max_g", ""), row.get("max_v", ""), row.get("max_p", ""), row.get("max_fill", ""), row.get("e5", "")),
            ):
                if fnum(g) > 0 and fnum(v) > 0:
                    out.append({**common, "kind": kind, "charge_g": fnum(g), "velocity_ms": fnum(v),
                                "pressure_bar": fnum(p) or "", "fill_pct": fnum(fill) or "", "e5_J": fnum(e5) or ""})
    with open(args.output, "w", newline="", encoding="utf-8") as fh:
        w = csv.DictWriter(fh, FIELDS)
        w.writeheader()
        w.writerows(out)
    print(f"{len(out)} samples -> {args.output} ({skipped} rows skipped)", file=sys.stderr)
    print("cartridges not found:", ", ".join(f"{k} ({v})" for k, v in sorted(miss.items())), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
