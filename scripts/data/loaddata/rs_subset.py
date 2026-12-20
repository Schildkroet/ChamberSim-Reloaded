#!/usr/bin/env python3
"""Builds the validated Reload Swiss load subset from the merged raw extraction (rs_extract.py + rs_pdf_extract.py + rs_merge.py).

    rs_subset.py [--raw sources/samples/rs_samples.csv] [--data data] [--out sources/loads]

Every raw row is checked without a solver: units and ranges, known cartridge and powder, E5 and fill consistency, seating
depth and COL, a unique validated standard-jacketed bullet record (data/projectiles, gValid, construction checked), the
primer type against the cartridge, and start / maximum pair consistency. Kept rows are written to rs_clean.csv with the
matched record's geometry and start values (glen, gdia, gmass, gtailtype, tail dimensions, gpressure, gfriction, gmaterial),
the class (cls: rifle / pistol), primer_type and any warnings. Every rejected row is in rs_removed.csv with its checks and
reasons; rs_summary.txt and rs_manifest.json hold the counts, bullet allowlist and input hashes.

Standard bullets are lead-core bullets in a copper-alloy jacket. Rejected: copper / monolithic / turned lead-free,
brass / tin / steel / AP / tracer / incendiary, coated / plated bullets, cast or swaged lead, and unmatched or ambiguous
records. A load's physical start pressure is the record's gpressure plus the primer type's offset in data/physical/primers.json
(csr_eval applies the column primer_type once; see tst_core primerGivesTheStartPressure).
"""
import argparse
import collections
import csv
import hashlib
import json
import math
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent))
from samples_common import Records, bullet_words, rs_powder, text_or_empty  # noqa: E402
from primers import classify as primer_type, TYPES  # noqa: E402
from start_pressure import estimate, LEAD_MAKERS, LEAD_WORDS  # noqa: E402
import recordfiles  # noqa: E402

FIELDS = ["powder", "caliber", "pmax_bar", "bullet", "bullet_gr", "bullet_dia_mm", "bullet_len_mm", "len_source", "tail_type",
          "col_mm", "barrel_mm", "twist_mm", "kind", "charge_g", "velocity_ms", "pressure_bar", "fill_pct", "e5_J", "case_maker",
          "primer", "primer_type", "source", "source_ref", "page", "extracted"]
CLEAN_EXTRA = ["cls", "bullet_record", "glen", "gdia", "gmass", "gtailtype", "gtaildiaA", "gtaildiaB", "gtailh", "gpressure",
               "gfriction", "gmaterial", "seating_depth_mm", "fill_calc_pct", "warnings"]
REMOVED_EXTRA = ["checks", "reasons"]

NON_STANDARD = re.compile(
    r"\b(coated|beschichtet|powder ?coat|polymer[- ]?coat|moly|nylon|hpc|resin|plated|verkupfert|blei|bleifrei|lead[- ]?free|"
    r"cast|swaged|solid|monolithic|mono|copper|kupfer|messing|brass|steel|stahl|stainless|tungsten|wolfram|tin|zinn|zinc|zink|"
    r"ap|armor ?piercing|panzerbrechend|tracer|leuchtspur|incendiary|brand|hornady cx|ecx|trx|tsx|ttsx|lrx|gmx|e-?tip|"
    r"monoflex|tac-?t[xx]|tac-?xp|xpb|x-bullet|cutting edge|lehigh|naturalis|ecostrike|powerhead|kupferjagd|kdg|kjg|"
    r"plainsmaster|peregrine|vlr|bushmaster|classic hunter|scorion|unic|vor-tx|copper impact|"
    r"sax|fox|hasler|styria|gpa|sologne|ariete|cx)\b")
BMG_CAL = re.compile(r"(50\s*BMG|12[.,]7\s*x\s*(99|108)|14[.,]5\s*x\s*114|416\s*Barrett)", re.I)
AA_FAMILY = {"SP", "SPM", "LP", "LPM"}
R_FAMILY = {"SR", "SRM", "LR", "LRM"}


def num(r: dict, key: str):
    try:
        v = float(str(r.get(key, "")).replace(",", "."))
        return v if math.isfinite(v) else None
    except (TypeError, ValueError):
        return None


def finite(v) -> bool:
    return v is not None and math.isfinite(v)


def std_bullet(p: dict) -> bool:
    """A validated lead-core jacketed standard bullet (no copper / lead / coated / special construction)."""
    if not p.get("gValid") or p.get("gmaterial"):
        return False
    txt = f"{p.get('mname', '')} {p.get('pname', '')}".lower()
    if p.get("mname", "").lower() in LEAD_MAKERS or re.search(LEAD_WORDS, txt) or NON_STANDARD.search(txt):
        return False
    return estimate(p.get("mname", ""), p.get("pname", ""), p.get("caliber", ""), handgun=False)[1] == "jacketed"


def usual_primer(cal: dict) -> str:
    p = text_or_empty(cal.get("primer", ""))
    if p in TYPES:
        return p
    typ = str(cal.get("ciptype", ""))
    if typ.startswith(("5", "7")):
        return ""
    pistol = "/tab-iv/" in str(cal.get("cippdf", "")) or typ.startswith("4")
    p1 = num(cal, "P1") or num(cal, "R1") or 0.0
    small = p1 > 0.0 and p1 < (11.0 if pistol else 11.25)
    code = ("S" if small else "L") + ("P" if pistol else "R")
    if typ.startswith("3"):
        code += "M"
    return code


def cal_class(cal: dict) -> str:
    return "pistol" if ("/tab-4/" in str(cal.get("cippdf", "")) or "/tab-iv/" in str(cal.get("cippdf", "")) or
                        str(cal.get("ciptype", "")).startswith("4")) else "rifle"


def hash_files(paths: list[Path]) -> str:
    h = hashlib.sha256()
    for p in sorted(set(paths)):
        h.update(str(p.name).encode())
        h.update(p.read_bytes())
    return h.hexdigest()


def bullet_matches(recs: Records, allow: list[dict], row: dict, maker: str, btype: str):
    """(record, rejection reason) of the unique standard record matching maker, weight, diameter and type words."""
    grains, dia = num(row, "bullet_gr"), num(row, "bullet_dia_mm")
    allc = recs.candidates(maker, grains, dia)
    allowc = [p for p in allow if p["mname"].lower() == maker.lower() and abs(p["gmass"] - grains) < 0.8 and abs(p["gdia"] - dia) < 0.06]
    if not allc and not allowc:
        return None, f"bullet: no record for {maker} {grains:g} gr, {dia:g} mm"
    if not allowc:
        detail = "; ".join(f"{p['mname']} {p['pname']}: "
                           f"{'not validated' if not p.get('gValid') else 'construction not standard'}" for p in allc[:4])
        return None, f"bullet: no validated standard record ({detail})"
    words = bullet_words(maker, btype)
    score = lambda p: sum(w in p["pname"].lower() for w in words)  # noqa: E731
    top = max(map(score, allowc))
    if top == 0:
        return None, f"bullet: type '{btype}' matches no record ({'; '.join(p['pname'] for p in allowc[:3])})"
    tops = [p for p in allowc if score(p) == top]
    if len(tops) != 1:
        return None, f"bullet: ambiguous record ({'; '.join(p['pname'] for p in tops[:4])})"
    rec = tops[0]
    if NON_STANDARD.search(f"{maker} {btype}".lower()):
        return None, f"bullet: construction not standard ({maker} {btype})"
    return rec, ""


def fill_calculated(row: dict, cal: dict, rec: dict, depth_mm: float, powder_data: dict):
    q = powder_data.get(row["powder"])
    v = num(cal, "V")
    if not q or not v or v <= 0 or not rec.get("gdia") or depth_mm <= 0:
        return None
    case_cm3 = v * 0.06479891  # grain of water -> cm3
    rc = float(rec["gdia"]) / 20.0  # radius in cm
    intrusion = math.pi * rc * rc * (depth_mm / 10.0)
    free = case_cm3 - intrusion
    if free <= 0:
        return None
    return 100.0 * num(row, "charge_g") / (float(q["bulk_density_g_l"]) * free / 1000.0)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--raw", type=Path, default=HERE / "sources" / "samples" / "rs_samples.csv")
    ap.add_argument("--data", type=Path, default=HERE.parents[2] / "data")
    ap.add_argument("--out", type=Path, default=HERE / "sources" / "loads")
    ap.add_argument("--powder-table", type=Path, default=HERE / "rs_powder_data.csv")
    args = ap.parse_args()
    if not args.raw.exists():
        print(f"missing {args.raw} (run rs_extract.py, rs_pdf_extract.py, rs_merge.py first)", file=sys.stderr)
        return 2
    recs = Records(args.data)
    projectiles = [r for _, r in recordfiles.read(args.data / "projectiles")]
    allow = [p for p in projectiles if std_bullet(p)]
    powder_data = {r["powder"].upper(): r for r in csv.DictReader(open(args.powder_table, encoding="utf-8"))}
    cals = {}
    for f in sorted((args.data / "calibers").glob("*.json")):
        d = json.loads(f.read_text(encoding="utf-8"))
        for c in (d if isinstance(d, list) else [d]):
            cals[c.get("cipname", "")] = c
    rows = list(csv.DictReader(open(args.raw, newline="", encoding="utf-8")))
    rejected: list[dict] = []
    candidates: list[tuple[dict, dict, list[str]]] = []

    for r in rows:
        r = {k: (r.get(k) or "").strip() for k in FIELDS}
        reasons: list[str] = []
        warnings: list[str] = []
        r["powder"] = rs_powder(r["powder"])
        cal = cals.get(r["caliber"])
        if not cal:
            reasons.append(f"cartridge: unknown '{r['caliber']}'")
            rejected.append({**r, "checks": "cartridge", "reasons": "; ".join(reasons)})
            continue
        cls = cal_class(cal)
        r["cls"] = cls
        if r["powder"] not in powder_data:
            reasons.append(f"powder: unknown '{r['powder']}'")
        # numeric source integrity
        charge, vel, pressure = num(r, "charge_g"), num(r, "velocity_ms"), num(r, "pressure_bar")
        grains, dia, col, barrel, twist = (num(r, k) for k in ("bullet_gr", "bullet_dia_mm", "col_mm", "barrel_mm", "twist_mm"))
        for name, v in (("charge_g", charge), ("velocity_ms", vel), ("bullet_gr", grains), ("bullet_dia_mm", dia)):
            if not finite(v) or v <= 0:
                reasons.append(f"source: {name} missing or not positive")
        if not finite(pressure):
            reasons.append("source: pressure missing")
        elif not 50.0 <= pressure <= 9000.0:
            reasons.append(f"source: pressure {pressure:g} bar out of range")
        if not finite(col) or not 15.0 <= col <= 150.0:
            reasons.append("source: COL missing or out of range")
        if not finite(barrel) or not 50.0 <= barrel <= 1200.0:
            reasons.append("source: barrel length missing or out of range")
        if not finite(twist):
            reasons.append("source: twist missing")
        elif not 50.0 <= twist <= 1200.0:
            reasons.append(f"source: twist {twist:g} mm out of range")
        if finite(charge) and charge > 20.0:
            reasons.append(f"source: charge {charge:g} g out of range")
        if finite(vel) and not 60.0 <= vel <= 1750.0:
            reasons.append(f"source: velocity {vel:g} m/s out of range")
        if finite(grains) and not 15.0 <= grains <= 950.0:
            reasons.append(f"source: bullet mass {grains:g} gr out of range")
        fill_pub, e5 = num(r, "fill_pct"), num(r, "e5_J")
        if fill_pub is not None and not 0.0 <= fill_pub <= 150.0:
            reasons.append(f"source: fill ratio {fill_pub:g} % out of range")
        if e5 is not None and e5 <= 0.0:
            reasons.append("source: E5 not positive")
        # E5 consistency (kinetic energy)
        if finite(e5) and finite(grains) and finite(vel):
            ke = 0.5 * grains * 0.06479891e-3 * vel * vel
            if ke > 0 and abs(e5 / ke - 1.0) > 0.10:
                reasons.append(f"energy: E5 {e5:g} J vs kinetic energy {ke:g} J")
        # bullet record alignment
        maker, btype = recs.split(r["bullet"])
        rec = None
        if not maker or not btype:
            reasons.append(f"bullet: maker or type missing in '{r['bullet']}'")
        elif finite(grains) and finite(dia):
            rec, why = bullet_matches(recs, allow, r, maker, btype)
            if why:
                reasons.append(why)
        if rec:
            for k in ("glen", "gdia", "gmass", "gpressure"):
                if not num(rec, k):
                    reasons.append(f"bullet: record {rec['mname']} {rec['pname']} has no {k}")
            if finite(grains) and abs(float(rec["gmass"]) - grains) > 1.0:
                reasons.append(f"bullet: mass {grains:g} gr vs record {rec['gmass']:g} gr")
            if finite(dia) and abs(float(rec["gdia"]) - dia) > 0.10:
                reasons.append(f"bullet: diameter {dia:g} mm vs record {rec['gdia']:g} mm")
            g1 = num(cal, "G1")
            if g1 and abs(float(rec["gdia"]) - g1) > 0.15:
                reasons.append(f"bullet: record diameter {rec['gdia']:g} mm vs cartridge {g1:g} mm")
            L3, glen = num(cal, "L3"), num(rec, "glen")
            if not finite(L3) or not finite(glen):
                reasons.append("cartridge: case length or bullet length missing")
            elif finite(col):
                depth = L3 + glen - col
                if depth <= 0:
                    reasons.append(f"geometry: seating depth {depth:.2f} mm not positive")
                elif depth > glen + 0.01 or depth > L3 + 0.01:
                    reasons.append(f"geometry: seating depth {depth:.2f} mm exceeds bullet/case")
                if col < L3 - 0.01:
                    reasons.append(f"geometry: COL {col:g} mm below case length {L3:g} mm")
                l6 = num(cal, "L6")
                if l6 and col > l6 * 1.02:
                    reasons.append(f"geometry: COL {col:g} mm above max {l6:g} mm")
        # primer type and matching
        ptext = text_or_empty(r["primer"])
        ptype = primer_type(ptext)
        if not ptype or ptype not in TYPES:
            reasons.append(f"primer: unknown '{r['primer']}'")
        else:
            r["primer_type"] = ptype
            cal_name = r["caliber"]
            is_bmg_cal = bool(BMG_CAL.search(cal_name))
            if ptype == "BMG":
                if not is_bmg_cal:
                    reasons.append(f"primer: BMG in {cal_name}")
            elif is_bmg_cal:
                reasons.append(f"primer: {ptype} in BMG cartridge {cal_name}")
            elif cls == "pistol" and ptype not in AA_FAMILY:
                reasons.append(f"primer: rifle type {ptype} in pistol cartridge {cal_name}")
            elif cls == "rifle" and ptype not in R_FAMILY:
                reasons.append(f"primer: pistol type {ptype} in rifle cartridge {cal_name}")
            else:
                usual = usual_primer(cal)
                if usual and ptype[0] != usual[0]:
                    reasons.append(f"primer: {ptype} size vs cartridge usual {usual}")
                elif usual and (ptype.endswith("M") != usual.endswith("M")):
                    warnings.append(f"primer_magnum_vs_caliber:{ptype}/{usual}")
        # pressure limit
        pmax = num(cal, "Pmax")
        if finite(pressure) and pmax:
            if pressure > (2.0 if cls == "pistol" else 1.25) * pmax:
                reasons.append(f"pressure: {pressure:g} bar above permitted {pmax:g} bar")
            if r["kind"] == "start" and pressure < 0.4 * pmax:
                warnings.append("start_pressure_low")
        # fill cross-check
        if rec and finite(col) and num(cal, "L3") and num(rec, "glen") and fill_pub is not None:
            depth = float(cal["L3"]) + float(rec["glen"]) - col
            calc_fill = fill_calculated(r, cal, rec, depth, powder_data)
            r["fill_calc_pct"] = f"{calc_fill:.1f}" if calc_fill is not None else ""
            if calc_fill is not None and abs(calc_fill / fill_pub - 1.0) > 0.30:
                reasons.append(f"fill: calculated {calc_fill:.0f} % vs published {fill_pub:g} %")
            elif calc_fill is not None and abs(calc_fill / fill_pub - 1.0) > 0.20:
                warnings.append("fill_off_20pct")
        if not r["case_maker"]:
            warnings.append("case_maker_missing")
        if reasons:
            rejected.append({**r, "checks": "+".join(sorted({x.split(":", 1)[0] for x in reasons})), "reasons": "; ".join(reasons)})
            continue
        # record data into the clean row
        r.update({"bullet_record": f"{rec['mname']} {rec['pname']}".strip(), "glen": str(rec["glen"]), "gdia": str(rec["gdia"]),
                  "gmass": str(rec["gmass"]), "gtailtype": str(int(rec.get("gtailtype", 0) or 0)),
                  "gtaildiaA": str(rec.get("gtaildiaA", "") or ""), "gtaildiaB": str(rec.get("gtaildiaB", "") or ""),
                  "gtailh": str(rec.get("gtailh", "") or ""), "gpressure": str(rec.get("gpressure", "") or ""),
                  "gfriction": str(rec.get("gfriction", "") or ""), "gmaterial": str(rec.get("gmaterial", "") or ""),
                  "warnings": "; ".join(warnings)})
        r["bullet_len_mm"] = f"{float(rec['glen']):.2f}"
        r["bullet_dia_mm"] = f"{float(rec['gdia']):g}"
        r["bullet_gr"] = f"{float(rec['gmass']):g}"
        r["tail_type"] = str(int(rec.get("gtailtype", 0) or 0))
        r["seating_depth_mm"] = f"{float(cal['L3']) + float(rec['glen']) - col:.2f}"
        candidates.append((r, rec, warnings))

    # duplicate / contradictory rows once bullets are aligned to their records
    by_load: dict[tuple, list[int]] = collections.defaultdict(list)
    for i, (r, rec, _) in enumerate(candidates):
        by_load[(r["powder"], r["caliber"], r["bullet_record"], r["kind"], r["col_mm"], r["barrel_mm"], r["twist_mm"],
                 r["primer_type"])].append(i)
    bad: dict[int, list[str]] = collections.defaultdict(list)
    for idx in by_load.values():
        idx = sorted(idx, key=lambda i: (num(candidates[i][0], "charge_g") or 0.0, i))
        # group by charge (within 0.3 %): copies with different velocities are a conflict, near-equal copies keep the first
        kept_local: list[int] = []
        for i in idx:
            ri = candidates[i][0]
            ci, vi = num(ri, "charge_g"), num(ri, "velocity_ms")
            twin = None
            for k in kept_local:
                rk = candidates[k][0]
                ck, vk = num(rk, "charge_g"), num(rk, "velocity_ms")
                if ci and ck and vi and vk and abs(ci / ck - 1.0) <= 0.003:
                    if abs(vi - vk) > 1.5 and abs(vi / vk - 1.0) > 0.05:
                        bad[i].append(f"duplicate: contradictory velocity {vi:g} vs {vk:g} m/s for one load")
                        bad[k].append(f"duplicate: contradictory velocity {vk:g} vs {vi:g} m/s for one load")
                    elif abs(vi - vk) <= max(1.5, 0.002 * max(vi, vk)):
                        twin = k
                    break
            if twin is None and i not in bad:
                kept_local.append(i)
            elif twin is not None and i not in bad:
                bad[i].append(f"duplicate: copy of row {twin} after bullet alignment")
    final = []
    for i, (r, rec, warnings) in enumerate(candidates):
        if i in bad:
            rejected.append({**r, "checks": "duplicate", "reasons": "; ".join(bad[i])})
        else:
            final.append((r, rec, warnings))

    # start / maximum pair consistency and scaled start pressures
    groups: dict[tuple, dict[str, list[int]]] = collections.defaultdict(lambda: {"start": [], "max": []})
    for i, (r, rec, _) in enumerate(final):
        groups[(r["powder"], r["caliber"], r["bullet_record"], r["col_mm"], r["barrel_mm"], r["twist_mm"], r["primer_type"])][r["kind"]].append(i)
    pair_bad: dict[int, list[str]] = collections.defaultdict(list)
    for g in groups.values():
        for s in g["start"]:
            for m in g["max"]:
                rs, rm = final[s][0], final[m][0]
                cs, cm = num(rs, "charge_g"), num(rm, "charge_g")
                vs, vm = num(rs, "velocity_ms"), num(rm, "velocity_ms")
                ps, pm = num(rs, "pressure_bar"), num(rm, "pressure_bar")
                if cs and cm and cs > cm * 1.001:
                    pair_bad[s].append(f"pair: start charge {cs:g} g above maximum {cm:g} g")
                    pair_bad[m].append(f"pair: maximum charge {cm:g} g below start {cs:g} g")
                if vs and vm and vm < vs * 0.98:
                    pair_bad[s].append(f"pair: start velocity {vs:g} above maximum {vm:g} m/s")
                    pair_bad[m].append(f"pair: maximum velocity {vm:g} below start {vs:g} m/s")
                if ps and pm and pm < ps * 0.95:
                    pair_bad[s].append(f"pair: start pressure {ps:g} above maximum {pm:g} bar")
                    pair_bad[m].append(f"pair: maximum pressure {pm:g} below start {ps:g} bar")
                if cs and cm and ps and pm and cm > cs * 1.02:
                    e = math.log(pm / ps) / math.log(cm / cs)
                    if abs(e - 1.0) < 0.15:
                        final[s][0]["warnings"] = "; ".join(filter(None, [final[s][0]["warnings"], "scaled_start_pressure"]))
    clean = []
    for i, (r, rec, warnings) in enumerate(final):
        if i in pair_bad:
            rejected.append({**r, "checks": "pair", "reasons": "; ".join(pair_bad[i])})
        else:
            clean.append(r)

    # outputs
    args.out.mkdir(parents=True, exist_ok=True)
    clean_fields = FIELDS + CLEAN_EXTRA
    with open(args.out / "rs_clean.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, clean_fields, extrasaction="ignore")
        w.writeheader()
        w.writerows(clean)
    with open(args.out / "rs_removed.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, FIELDS + REMOVED_EXTRA, extrasaction="ignore")
        w.writeheader()
        w.writerows(rejected)
    # summary and manifest
    def count(rows_, key):
        return collections.Counter(r.get(key, "") for r in rows_)

    def counts_block(rows_):
        return {
            "by_powder": dict(sorted(count(rows_, "powder").items())),
            "by_caliber": dict(sorted(count(rows_, "caliber").items())),
            "by_class": dict(sorted(count(rows_, "cls").items())),
            "by_bullet": dict(sorted(count(rows_, "bullet_record").items())),
            "by_primer": dict(sorted(count(rows_, "primer_type").items())),
            "by_kind": dict(sorted(count(rows_, "kind").items())),
            "by_source": dict(sorted(count(rows_, "source").items())),
        }

    reasons = collections.Counter()
    for r in rejected:
        for c in r["checks"].split("+") if r.get("checks") else []:
            reasons[c] += 1
    warnings_c = collections.Counter()
    for r in clean:
        for w in (r.get("warnings") or "").split(";"):
            w = w.strip().split(":", 1)[0]
            if w:
                warnings_c[w] += 1
    manifest = {
        "script": "rs_subset.py v1",
        "inputs": {"raw_sha256": hashlib.sha256(args.raw.read_bytes()).hexdigest(),
                   "projectiles_sha256": hash_files(list((args.data / "projectiles").glob("*.json"))),
                   "calibers_sha256": hash_files(list((args.data / "calibers").glob("*.json"))),
                   "powder_table_sha256": hashlib.sha256(args.powder_table.read_bytes()).hexdigest()},
        "counts": {"raw": len(rows), "clean": len(clean), "removed": len(rejected), "allowlist_records": len(allow)},
        "clean": counts_block(clean),
        "removed_checks": dict(sorted(reasons.items())),
        "warnings": dict(sorted(warnings_c.items())),
        "allowlist": sorted(f"{p['mname']} {p['pname']}" for p in allow),
    }
    (args.out / "rs_manifest.json").write_text(json.dumps(manifest, indent=1, ensure_ascii=False, sort_keys=True) + "\n", encoding="utf-8")
    lines = [f"RS subset: {len(rows)} raw -> {len(clean)} clean, {len(rejected)} removed; {len(allow)} standard validated bullet records in the allowlist",
             "clean by class: " + ", ".join(f"{k} {v}" for k, v in sorted(manifest["clean"]["by_class"].items())),
             "clean by powder: " + ", ".join(f"{k} {v}" for k, v in manifest["clean"]["by_powder"].items()),
             "clean by primer: " + ", ".join(f"{k} {v}" for k, v in manifest["clean"]["by_primer"].items()),
             "removed by check: " + ", ".join(f"{k} {v}" for k, v in sorted(reasons.items(), key=lambda x: (-x[1], x[0]))),
             "warnings: " + ", ".join(f"{k} {v}" for k, v in sorted(warnings_c.items()))]
    if clean:
        lines.append("cartridges: " + ", ".join(f"{k} ({v})" for k, v in manifest["clean"]["by_caliber"].items()))
        lines.append("bullets: " + ", ".join(f"{k} ({v})" for k, v in manifest["clean"]["by_bullet"].items()))
    (args.out / "rs_summary.txt").write_text("\n".join(lines) + "\n", encoding="utf-8")
    print("\n".join(lines[:6]))
    return 0


if __name__ == "__main__":
    sys.exit(main())
