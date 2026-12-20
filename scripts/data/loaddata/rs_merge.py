#!/usr/bin/env python3
"""Merges the Reload Swiss web and guide extractions into one deduplicated raw sample file with provenance.

    rs_merge.py [--web rs_web_samples.csv] [--pdf rs_pdf_samples.csv] [-o rs_samples.csv]

Both extractor outputs (rs_extract.py, rs_pdf_extract.py) have the same columns. Loads that both sources list are kept once:
same powder, cartridge, bullet mass and kind, charge within 0.3 %, velocity within 0.2 % (or 1.5 m/s), pressure within 0.5 %
when both have one, and cartridge length within 0.5 mm when both have one. The fuller row is kept (primer type, pressure,
fill ratio, web before guide) and empty cells are filled from the dropped copy. Start and maximum loads stay separate rows.
"""
import argparse
import csv
import re
import sys
from pathlib import Path

from samples_common import rs_powder

FIELDS = ["powder", "caliber", "pmax_bar", "bullet", "bullet_gr", "bullet_dia_mm", "bullet_len_mm", "len_source", "tail_type",
          "col_mm", "barrel_mm", "twist_mm", "kind", "charge_g", "velocity_ms", "pressure_bar", "fill_pct", "e5_J", "case_maker",
          "primer", "primer_type", "source", "source_ref", "page", "extracted"]


def n(v):
    try:
        return float(str(v).strip())
    except (TypeError, ValueError):
        return None


def norm_bullet(text: str) -> str:
    """Bullet text without spaces, hyphens and parenthetical calibers ("HPBT MK" = "HPBTMK", "Inter- lock" = "Interlock")."""
    return re.sub(r"[^a-z0-9]", "", re.sub(r"\([^)]*\)", "", text.lower()))


def near(a: dict, b: dict) -> bool:
    if (a["powder"], a["caliber"], a["kind"], round(n(a["bullet_gr"]) or 0, 1)) != \
       (b["powder"], b["caliber"], b["kind"], round(n(b["bullet_gr"]) or 0, 1)):
        return False
    if norm_bullet(a["bullet"]) != norm_bullet(b["bullet"]):
        return False
    ca, cb, va, vb = n(a["charge_g"]), n(b["charge_g"]), n(a["velocity_ms"]), n(b["velocity_ms"])
    if not ca or not cb or not va or not vb:
        return False
    if abs(ca / cb - 1.0) > 0.003 or abs(va - vb) > max(1.5, 0.002 * max(va, vb)):
        return False
    pa, pb = n(a["pressure_bar"]), n(b["pressure_bar"])
    if pa and pb and abs(pa / pb - 1.0) > 0.005:
        return False
    la, lb = n(a["col_mm"]), n(b["col_mm"])
    if la and lb and abs(la - lb) > 0.5:
        return False
    return True


def rank(r: dict, i: int):
    return (0 if r.get("primer_type") else 1, 0 if n(r.get("pressure_bar")) else 1, 0 if n(r.get("fill_pct")) else 1,
            0 if r.get("source") == "rs_web" else 1, i)


def merge_into(kept: dict, other: dict) -> None:
    for k in ("pressure_bar", "fill_pct", "e5_J", "case_maker", "primer", "primer_type", "page"):
        if not kept.get(k) and other.get(k):
            kept[k] = other[k]


def main() -> int:
    ap = argparse.ArgumentParser()
    here = Path(__file__).resolve().parent
    ap.add_argument("--web", type=Path, default=here / "sources" / "samples" / "rs_web_samples.csv")
    ap.add_argument("--pdf", type=Path, default=here / "sources" / "samples" / "rs_pdf_samples.csv")
    ap.add_argument("-o", "--output", type=Path, default=here / "sources" / "samples" / "rs_samples.csv")
    args = ap.parse_args()
    rows = []
    for path in (args.web, args.pdf):
        if not path.exists():
            print(f"missing {path} (run rs_extract.py / rs_pdf_extract.py first)", file=sys.stderr)
            return 2
        for r in csv.DictReader(open(path, newline="", encoding="utf-8")):
            r = {k: (r.get(k) or "").strip() for k in FIELDS}
            r["powder"] = rs_powder(r["powder"])
            rows.append(r)
    if not rows:
        print("no rows", file=sys.stderr)
        return 1
    groups: dict[tuple, list[int]] = {}
    for i, r in enumerate(rows):
        groups.setdefault((r["powder"], r["caliber"], r["kind"], round(n(r["bullet_gr"]) or 0, 1)), []).append(i)
    drop: dict[int, str] = {}
    for idx in groups.values():
        kept: list[int] = []
        for i in sorted(idx, key=lambda i: rank(rows[i], i)):
            twin = next((k for k in kept if near(rows[i], rows[k])), None)
            if twin is None:
                kept.append(i)
            else:
                merge_into(rows[twin], rows[i])
                drop[i] = f"copy of {rows[twin]['source']} (row {twin})"
    out = [r for i, r in enumerate(rows) if i not in drop]
    with open(args.output, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, FIELDS, extrasaction="ignore")
        w.writeheader()
        w.writerows(out)
    by_src = {}
    for r in out:
        by_src[r["source"]] = by_src.get(r["source"], 0) + 1
    print(f"{len(out)} rows -> {args.output}; dropped {len(drop)} near duplicates; by source: {by_src}", file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
