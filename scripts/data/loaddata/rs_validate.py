#!/usr/bin/env python3
"""Sanity checks and model diagnostics for the validated Reload Swiss subset (rs_subset.py outputs).

    rs_validate.py [--clean sources/loads/rs_clean.csv] [--eval build/release/csr_eval] [--measurements data/measurements]
                   [-o sources/loads/rs_validation.txt]

Checks the schema, numeric values and duplicates, counts by powder / cartridge / class / primer / bullet, simulates every
accepted row (no InvalidInput / ChargeTooHigh: csr_eval prints only rows it could simulate), reports velocity and pressure
errors split into rifle and pistol (all, and cartridges held out as every 4th in sorted order), start-to-maximum trends,
primer-group biases and the independent measurements (DEVA, proof house, own chronograph) that use Reload Swiss powders.
No row is removed here; model outliers remain visible in the report.
"""
import argparse
import collections
import csv
import json
import math
import re
import subprocess
import sys
import tempfile
from pathlib import Path

FIELDS = ["powder", "caliber", "bullet_record", "cls", "kind", "charge_g", "velocity_ms", "pressure_bar", "col_mm", "barrel_mm",
          "twist_mm", "primer_type", "seating_depth_mm"]
MEASURE = ["beschussamt_loads.csv", "deva_loads.csv", "proofhouse_loads.csv"]


def fval(r, k):
    try:
        v = float(r.get(k, ""))
        return v if math.isfinite(v) else None
    except (TypeError, ValueError):
        return None


def rms(vals):
    vals = [v for v in vals if v is not None and math.isfinite(v)]
    return 100.0 * math.sqrt(sum(v * v for v in vals) / len(vals)) if vals else float("nan")


def mean(vals):
    vals = [v for v in vals if v is not None and math.isfinite(v)]
    return 100.0 * sum(vals) / len(vals) if vals else float("nan")


def simulate(eval_exe: Path, rows: list[dict], tag: str):
    """[(idx, velocity, pressure)] of csr_eval --profile physical for the rows (in a temp CSV outside the tree)."""
    if not rows:
        return []
    with tempfile.TemporaryDirectory(prefix="csr_rsval_") as td:
        path = Path(td) / f"{tag}.csv"
        fields = list(dict.fromkeys(k for r in rows for k in r))
        with open(path, "w", newline="", encoding="utf-8") as f:
            w = csv.DictWriter(f, fields, extrasaction="ignore")
            w.writeheader()
            w.writerows(rows)
        out = subprocess.run([str(eval_exe), str(path), "--profile", "physical"], capture_output=True, text=True).stdout
    res = []
    for line in out.splitlines():
        a = line.split(",")
        if len(a) == 3:
            res.append((int(a[0]), float(a[1]), float(a[2])))
    return res


def err_block(title, rows, sim, out):
    by_idx = {i: (v, p) for i, v, p in sim}
    lines = [f"\n{title}"]
    for cls in ("rifle", "pistol"):
        sel = [(i, r) for i, r in enumerate(rows) if r.get("cls") == cls and i in by_idx]
        if not sel:
            continue
        ev, ep = [], []
        for i, r in sel:
            v, p = by_idx[i]
            pubv, pubp = fval(r, "velocity_ms"), fval(r, "pressure_bar")
            if pubv:
                ev.append(math.log(v / pubv))
            if pubp and p:
                ep.append(math.log(p / pubp))
        lines.append(f"  {cls:6s}: n={len(sel):4d}  velocity {rms(ev):5.2f} % rms ({mean(ev):+5.2f} %)  "
                     f"pressure {rms(ep):5.2f} % rms ({mean(ep):+5.2f} %)  n(p)={len(ep)}")
    out.extend(lines)


def main() -> int:
    ap = argparse.ArgumentParser()
    here = Path(__file__).resolve().parent
    ap.add_argument("--clean", type=Path, default=here / "sources" / "loads" / "rs_clean.csv")
    ap.add_argument("--removed", type=Path, default=here / "sources" / "loads" / "rs_removed.csv")
    ap.add_argument("--manifest", type=Path, default=here / "sources" / "loads" / "rs_manifest.json")
    ap.add_argument("--eval", type=Path, default=here.parents[2] / "build" / "release" / "csr_eval")
    ap.add_argument("--measurements", type=Path, default=here.parents[2] / "data" / "measurements")
    ap.add_argument("-o", "--output", type=Path, default=here / "sources" / "loads" / "rs_validation.txt")
    args = ap.parse_args()
    rows = list(csv.DictReader(open(args.clean, newline="", encoding="utf-8")))
    removed = list(csv.DictReader(open(args.removed, newline="", encoding="utf-8"))) if args.removed.exists() else []
    manifest = json.loads(args.manifest.read_text(encoding="utf-8")) if args.manifest.exists() else {}
    out = [f"RS subset validation: {len(rows)} clean rows, {len(removed)} removed (manifest clean={manifest.get('counts', {}).get('clean')})"]
    # schema and numeric checks
    problems = collections.Counter()
    for i, r in enumerate(rows):
        missing = [k for k in FIELDS if r.get(k, "") == ""]
        if missing:
            problems["missing fields"] += 1
        for k in ("charge_g", "velocity_ms", "pressure_bar", "col_mm", "barrel_mm", "twist_mm", "seating_depth_mm"):
            v = fval(r, k)
            if v is None or v <= 0:
                problems[f"bad {k}"] += 1
        if r.get("cls") not in ("rifle", "pistol"):
            problems["bad cls"] += 1
        if r.get("kind") not in ("start", "max"):
            problems["bad kind"] += 1
    # duplicate and contradictory keys (same load identity, including charge)
    keys = collections.Counter((r["powder"], r["caliber"], r["bullet_record"], r["kind"], r["col_mm"], r["barrel_mm"],
                                r["twist_mm"], r["primer_type"], r["charge_g"]) for r in rows)
    dups = sum(c - 1 for c in keys.values() if c > 1)
    out.append(f"schema: {dict(problems) if problems else 'ok'}; exact duplicate load keys: {dups}")
    # counts
    for key in ("powder", "cls", "primer_type", "kind", "bullet_record"):
        c = collections.Counter(r.get(key, "") for r in rows)
        if key == "bullet_record":
            out.append(f"bullets ({len(c)} distinct): " + ", ".join(f"{k} ({v})" for k, v in c.most_common(8)) + " ...")
        else:
            out.append(f"{key}: " + ", ".join(f"{k} {v}" for k, v in sorted(c.items())))
    low = [r["powder"] for r in rows if sum(1 for x in rows if x["powder"] == r["powder"]) < 40]
    low = sorted(set(low))
    out.append("powders with fewer than 40 clean loads (too few for a meaningful fit; kept only for diagnostics): " + (", ".join(low) or "none"))
    # simulation
    if args.eval.exists():
        sim = simulate(args.eval, rows, "clean")
        out.append(f"csr_eval physical: {len(sim)} of {len(rows)} clean rows simulated (no InvalidInput / ChargeTooHigh)")
        missing = sorted(set(range(len(rows))) - {i for i, _, _ in sim})
        if missing:
            out.append(f"  rows not simulated: {missing[:20]} ...")
        err_block("all clean rows:", rows, sim, out)
        held = set(sorted({r["caliber"] for r in rows})[3::4])
        hk = [i for i, r in enumerate(rows) if r["caliber"] in held]
        remap = {old: new for new, old in enumerate(hk)}
        err_block("held-out cartridges (every 4th sorted cartridge):", [rows[i] for i in hk],
                  [(remap[i], v, p) for i, v, p in sim if i in remap], out)
        # per powder
        out.append("\nper powder (clean subset, shipped physical values):")
        for p in sorted({r["powder"] for r in rows}):
            sel = [(i, r) for i, r in enumerate(rows) if r["powder"] == p and i in {j for j, _, _ in sim}]
            ev, ep = [], []
            for i, r in sel:
                v, pp = next((a, b) for j, a, b in sim if j == i)
                if fval(r, "velocity_ms"):
                    ev.append(math.log(v / fval(r, "velocity_ms")))
                if fval(r, "pressure_bar"):
                    ep.append(math.log(pp / fval(r, "pressure_bar")))
            out.append(f"  {p:4s} n={len(sel):3d}  v {rms(ev):5.2f} %  p {rms(ep):5.2f} %  ({mean(ep):+5.2f} %)")
        # start / max trends
        groups = collections.defaultdict(dict)
        for i, r in enumerate(rows):
            groups[(r["powder"], r["caliber"], r["bullet_record"], r["col_mm"], r["barrel_mm"], r["twist_mm"], r["primer_type"])][r["kind"]] = i
        simd = {i: (v, p) for i, v, p in sim}
        estart, emax, dv, dp, pv, pp = [], [], [], [], [], []
        for g in groups.values():
            if "start" not in g or "max" not in g:
                continue
            s, m = g["start"], g["max"]
            if s not in simd or m not in simd:
                continue
            rs, rm = rows[s], rows[m]
            cs, cm, ps, pm = fval(rs, "charge_g"), fval(rm, "charge_g"), fval(rs, "pressure_bar"), fval(rm, "pressure_bar")
            vs, vm = fval(rs, "velocity_ms"), fval(rm, "velocity_ms")
            if not all([cs, cm, ps, pm, vs, vm]) or cm <= cs * 1.02:
                continue
            sv, sp = simd[s]
            mv, mp = simd[m]
            dv.append(math.log(mv / sv) - math.log(vm / vs))
            dp.append(math.log(mp / sp) - math.log(pm / ps))
            pv.append(math.log(ps / pm) - math.log(cs / cm))
        out.append(f"\nstart/max pairs: {len(dv)} with both simulated; velocity gain error rms {rms(dv):.2f} % (mean {mean(dv):+.2f} %), "
                   f"pressure gain error rms {rms(dp):.2f} % (mean {mean(dp):+.2f} %)")
        # primer groups
        out.append("per primer type (pressure bias, mean):")
        for t in sorted({r.get("primer_type", "") for r in rows}):
            vals = []
            for i, r in enumerate(rows):
                if r.get("primer_type") == t and i in simd and fval(r, "pressure_bar"):
                    vals.append(math.log(simd[i][1] / fval(r, "pressure_bar")))
            if vals:
                out.append(f"  {t:4s} n={len(vals):3d}  mean {mean(vals):+5.2f} %  rms {rms(vals):5.2f} %")
        # independent measurements that name RS powders
        meas_rows = []
        if args.measurements.is_dir():
            for name in MEASURE:
                p = args.measurements / name
                if not p.exists():
                    continue
                for r in csv.DictReader(open(p, newline="", encoding="utf-8")):
                    if re.search(r"\bRS\d\d\b", r.get("powder", ""), re.I):
                        r = dict(r)
                        r["powder"] = rs_powder_name(r["powder"])
                        meas_rows.append((name, r))
            chrono = args.measurements / "own_chrono_loads.csv"
            if chrono.exists():
                for r in csv.DictReader(open(chrono, newline="", encoding="utf-8")):
                    if re.search(r"\bRS\d\d\b", r.get("powder", ""), re.I):
                        rr = {k: r.get(k, "") for k in ("caliber", "powder", "bullet", "bullet_dia_mm", "bullet_len_mm", "bullet_gr",
                                                        "tail_type", "charge_g", "barrel_mm", "col_mm")}
                        rr.update({"powder": rs_powder_name(r["powder"]), "velocity_ms": r.get("v_muzzle_ms", ""), "pressure_bar": "",
                                   "kind": "measured", "cls": "rifle", "twist_mm": ""})
                        meas_rows.append(("own_chrono_loads", rr))
        if meas_rows:
            by_file = collections.defaultdict(list)
            for name, r in meas_rows:
                by_file[name].append(r)
            out.append("\nindependent measurements with RS powders (diagnostic, not part of the clean subset):")
            for name, rs in sorted(by_file.items()):
                res = simulate(args.eval, rs, name)
                if not res:
                    out.append(f"  {name}: {len(rs)} rows, none simulated")
                    continue
                ev, ep = [], []
                for i, v, pp in res:
                    r = rs[i]
                    if fval(r, "velocity_ms"):
                        ev.append(math.log(v / fval(r, "velocity_ms")))
                    if fval(r, "pressure_bar") and pp:
                        ep.append(math.log(pp / fval(r, "pressure_bar")))
                p_txt = f"pressure {rms(ep):.2f} % ({mean(ep):+.2f} %)" if ep else "pressure n/a"
                out.append(f"  {name:20s}: {len(res)} of {len(rs)} simulated, velocity {rms(ev):.2f} % ({mean(ev):+.2f} %), {p_txt}")
    else:
        out.append(f"csr_eval not found ({args.eval}); simulation checks skipped")
    report = "\n".join(out)
    args.output.write_text(report + "\n", encoding="utf-8")
    print(report)
    return 0


def rs_powder_name(text: str) -> str:
    m = re.search(r"\bRS\s*0*(\d{1,2})\b", text, re.I)
    return f"ReloadSwiss RS{int(m[1]):02d}" if m else text


if __name__ == "__main__":
    sys.exit(main())
