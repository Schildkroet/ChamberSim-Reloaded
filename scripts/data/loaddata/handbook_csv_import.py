#!/usr/bin/env python3
"""Turns the transcribed load tables (CSV, one file per book) into fit samples: the Hornady Handbook 10th edition, the Lyman Reloading
Handbook 50th edition and the MidwayUsa LoadMap ladders (357 Magnum, 44 Remington Magnum, 45 ACP, 9 mm).

    handbook_csv_import.py --hornady-ladder H_ladder.csv --hornady-loads H_loads.csv --lyman L_loads.csv --midway M1.csv M2.csv ... --outdir DIR
                           [--existing sources/samples] [--data data]

Writes DIR/hornady10_samples.csv, lyman50_samples.csv (jacketed / plated), lyman50_cast_samples.csv (cast lead, gmaterial = lead) and midway_samples.csv, plus
DIR/rejects.csv (rows that were not read, with the reason) and DIR/import_report.txt. The sample files have the columns of the other extractors
(`../samples/*.csv`, `samples_common.py`).

* The tables carry no barrel length: it is taken from the existing samples of the same cartridge (and bullet weight, powder) of the same book family
  (Hornady / Lyman) or of any source (MidwayUsa), the column `barrel_assumed` = 1 says so. Lyman rows of a "10in bbl" variant use that barrel.
* Pressures: psi -> bar; C.U.P. values are not pressures of the model and stay out. The MidwayUsa ladder has a psi value for every step.
* Rows that an existing sample file already has (same cartridge and powder, charge within 0.3 %, velocity within 0.1 %, whatever the bullet's recorded weight) are left out with --existing.
* A row with a status other than OK / OK* / REVIEWED, a charge or velocity out of range or an unknown cartridge is rejected.
"""
import argparse
import collections
import csv
import json
import re
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))
sys.path.insert(0, str(HERE.parent))
from samples_common import Records  # noqa: E402

GR = 0.06479891
IN = 25.4
FPS = 0.3048
PSI = 0.0689476
FIELDS = ["powder", "caliber", "pmax_bar", "bullet", "bullet_gr", "bullet_dia_mm", "bullet_len_mm", "len_source", "tail_type", "col_mm", "barrel_mm",
          "barrel_assumed", "twist_mm", "kind", "charge_g", "velocity_ms", "pressure_bar", "primer", "gmaterial"]

# --- powders -----------------------------------------------------------------------------------------------------------------------------------
PROPELLANTS = {}  # squashed pname -> [(maker, pname)]


def squash(s: str) -> str:
    return re.sub(r"[^a-z0-9]", "", s.lower().replace("'", ""))


def load_powders(data: Path):
    for f in sorted((data / "propellants").glob("*.json")):
        for r in json.loads(f.read_text(encoding="utf-8")):
            PROPELLANTS.setdefault(squash(r["pname"]), []).append((r["mname"], r["pname"]))


MAKER_WORDS = {"accurate arms": "Accurate", "accurate": "Accurate", "acc": "Accurate", "alliant": "Alliant", "hodgdon": "Hodgdon", "imr": "IMR", "vihtavuori": "Vihtavuori",
               "viht": "Vihtavuori", "winchester": "Winchester", "win": "Winchester", "norma": "Norma", "vectan": "Vectan", "ramshot": "Ramshot", "sw": "Shooters World"}
# names as the books print them -> (maker, project name)
ALIAS = {"power pro 1200 r": ("Alliant", "1200-R"), "power pro 2000 mr": ("Alliant", "2000-MR"), "power pro 4000 mr": ("Alliant", "4000-MR"),
         "4000-mr": ("Alliant", "4000-MR"), "300-mp": ("Alliant", "Power Pro 300-MP"), "power pro 300-mp": ("Alliant", "Power Pro 300-MP"),
         "power pro varmint": ("Alliant", "Varmint"), "power-pro-varmint": ("Alliant", "Varmint"), "ar-comp": ("Alliant", "AR-Comp"),
         "alliant rl-7": ("Alliant", "Reloder 7"), "rx7": ("Alliant", "Reloder 7"), "rx-10": ("Alliant", "Reloder 10X"), "alliant rl-10x": ("Alliant", "Reloder 10X"),
         "xmr-5744": ("Accurate", "5744"), "xmp5744": ("Accurate", "5744"), "accurate arms xmp5744": ("Accurate", "5744"), "acc.4350": ("Accurate", "4350"),
         "magpro": ("Accurate", "Magpro"), "h4831 sc": ("Hodgdon", "H4831SC"), "h-4831sc": ("Hodgdon", "H4831SC"), "win autocomp": ("Hodgdon", "AutoComp"),
         "autocomp": ("Hodgdon", "AutoComp"), "win supreme 780": ("Hodgdon", "Supreme 780"), "win wsf": ("Hodgdon", "WSF"), "wsf": ("Hodgdon", "WSF"),
         "titegroup": ("Hodgdon", "Titegroup"), "benchmark": ("Hodgdon", "Benchmark"), "bl-c(2)": ("Hodgdon", "BL-C(2)"), "pb": ("IMR", "PB"),
         "sr-7625": ("IMR", "SR 7625"), "sr7625": ("IMR", "SR 7625"), "imr sr7625": ("IMR", "SR 7625"), "imr sr4756": ("IMR", "SR 4756"), "sr-4756": ("IMR", "SR 4756"),
         "imr sr-4756": ("IMR", "SR 4756"), "sr-4759": ("IMR", "SR 4759"), "imr sr-4759": ("IMR", "SR 4759"), "imr 700 x": ("IMR", "700-X"), "imr 800 x": ("IMR", "800-X"),
         "imr 700x": ("IMR", "700-X"), "imr 800x": ("IMR", "800-X"), "700x": ("IMR", "700-X"), "800x": ("IMR", "800-X"), "imr 8208 xbr": ("IMR", "8208 XBR"),
         "8208xbr": ("IMR", "8208 XBR"), "imr-8208xbr": ("IMR", "8208 XBR"), "imr-4007": ("IMR", "4007 SSC"), "imr 4007 ssc": ("IMR", "4007 SSC"),
         "imr-4007ssc": ("IMR", "4007 SSC"), "imr-7828": ("IMR", "7828"), "imr 7828 ssc": ("IMR", "7828 SSC"), "norma 203 b": ("Norma", "203-B"),
         "norma urp": ("Norma", "URP"), "hodgdon 110": ("Hodgdon", "H110"), "hodgdon 4227": ("Hodgdon", "H4227"), "hodgdon lil' gun": ("Hodgdon", "Lil'Gun"),
         "lil' gun": ("Hodgdon", "Lil'Gun"), "lil'gun": ("Hodgdon", "Lil'Gun"), "big game": ("Ramshot", "Big Game"), "big-game": ("Ramshot", "Big Game"),
         "x-terminator": ("Ramshot", "X-Terminator"), "true blue": ("Ramshot", "True Blue"), "zip": ("Hodgdon", "ZIP"), "clays": ("Hodgdon", "Clays"),
         "hunter": ("Ramshot", "Hunter"), "silhouette": ("Ramshot", "Silhouette"), "enforcer": ("Ramshot", "Enforcer"), "magnum": ("Ramshot", "Magnum"),
         "tac": ("Ramshot", "TAC"), "american select": ("Alliant", "American Select"), "amer.-select": ("Alliant", "American Select"),
         "us 869": ("Hodgdon", "US 869"), "us-869": ("Hodgdon", "US 869"), "trail boss": ("Hodgdon", "Trail Boss"), "trail-boss": ("Hodgdon", "Trail Boss"),
         "universal": ("Hodgdon", "Universal"), "hodgdon universal": ("Hodgdon", "Universal"), "ba10": ("Vectan", "Ba10"), "vectan sp 2": ("Vectan", "SP 2"),
         "vectan sp 3": ("Vectan", "SP 3"), "vectan sp 10": ("Vectan", "SP 10"), "vectan 2000": ("Vectan", "Tubal 2000"), "vectan 3000": ("Vectan", "Tubal 3000"),
         "vectan 5000": ("Vectan", "Tubal 5000"), "vectan ao": ("Vectan", "A0"), "vectan a1": ("Vectan", "A1"), "vectan as": ("Vectan", "AS"),
         "sw auto pistol": ("Shooters World", "Auto Pistol"), "sw blackout": ("Shooters World", "Blackout"), "sw clean shot": ("Shooters World", "Clean Shot"),
         "sw tactical rifle": ("Shooters World", "Tactical Rifle"), "solo 1000": ("Accurate", "Solo 1000"), "levevolution": ("Hodgdon", "LEVERevolution"),
         "leverevolution": ("Hodgdon", "LEVERevolution"), "lever-evolution": ("Hodgdon", "LEVERevolution"), "h50bmg": ("Hodgdon", "H50BMG"),
         "hornady leverevolution": ("Hodgdon", "LEVERevolution"), "xmp 5744": ("Accurate", "5744")}
SKIP_POWDERS = ("goex", "pyrodex", "19mm", "schmidt")  # black powder substitutes, mangled headers
CLASS_PREFIX = [(r"^(?:rl|rx|reloder|reloader)[- ]?(\d+x?)$", "Alliant", "Reloder {}")]
WORD_PREFIX = re.compile(r"^(accurate arms|accurate|alliant|hodgdon|imr|vihtavuori|viht|winchester|win|norma|vectan|ramshot|acc|sw)[- .]+", re.I)


def powder(raw: str):
    """(maker, name) -> "Maker Name" of the project's spelling, the best guess for a powder without a record; None for what is no powder."""
    raw = raw.strip().replace("’", "'")
    low = raw.lower()
    if any(low.startswith(s) for s in SKIP_POWDERS) or not raw:
        return None
    if low in ALIAS:
        m, n = ALIAS[low]
        return f"{m} {n}"
    maker = None
    base = raw
    if m := WORD_PREFIX.match(raw):
        maker, base = MAKER_WORDS[m[1].lower()], raw[m.end():]
    if f"{maker} {base}".lower() in ALIAS if maker else False:
        m_, n_ = ALIAS[f"{maker} {base}".lower()]
        return f"{m_} {n_}"
    for pat, mk, fmt in CLASS_PREFIX:
        if m := re.match(pat, base, re.I):
            return f"{mk} {fmt.format(m[1].upper())}"
    key = squash(base)
    variants = [key]
    if maker == "Winchester" or maker is None:
        variants.append("w" + key)
    if maker == "Vihtavuori" or maker is None:
        variants.append("n" + key.lstrip("n"))
        variants.append(key if key.startswith(("n", "2", "3")) else "n" + key)
    if maker == "Accurate" or maker is None:
        variants += ["no" + key.lstrip("no"), "lt" + key.lstrip("lt")]
    if maker == "Hodgdon" or maker is None:
        variants.append("h" + key.lstrip("h"))
    if maker == "IMR" or maker is None:
        variants.append(key.lstrip("imr"))
    for v in variants:
        found = PROPELLANTS.get(v, [])
        if maker:
            found = [f for f in found if f[0] == maker]
        if len(found) == 1:
            return f"{found[0][0]} {found[0][1]}"
        if len(found) > 1:  # same name at several makers (e.g. 700-X): the maker of the prefix, else the first
            return f"{found[0][0]} {found[0][1]}"
    return f"{maker} {base.strip()}" if maker else None


# --- bullets -----------------------------------------------------------------------------------------------------------------------------------
LYMAN_MAKER = [(r"v-?max|xtp|ftx|sst|gmx|interlock|interbond|a-?max|nxt|ntx|hornady|eld|hap", "Hornady"), (r"sierra|blitz|gameking|matchking|smk|sbt|spt|hpbt", "Sierra"),
               (r"nosler|partition|ballistic tip|accubond|e-tip|scirocco|bt$", "Nosler"), (r"barnes|tsx|ttsx|xpb|varmint grenade|tac-xp|\bx\b", "Barnes"),
               (r"speer|gold dot|hot-?cor|gdsp|grand slam|tnt", "Speer"), (r"silvertip|winchester|ballistic silvertip", "Winchester"), (r"remington|core-?lokt", "Remington"),
               (r"federal|trophy bonded", "Federal"), (r"swift|a-frame|scirocco", "Swift"), (r"berger", "Berger"), (r"lapua", "Lapua"), (r"cutting edge", "Cutting Edge")]


def bullet_maker(text: str, default="") -> str:
    for pat, maker in LYMAN_MAKER:
        if re.search(pat, text.lower()):
            return maker
    return default


def clean_bullet(s: str) -> str:
    return re.sub(r"\s+", " ", s.replace("®", "").replace("™", "")).strip()


def num(s):
    try:
        return float(str(s).replace(",", ""))
    except ValueError:
        return None


# --- barrels -----------------------------------------------------------------------------------------------------------------------------------
class Barrels:
    """Barrel lengths (mm) of the existing samples by (caliber, bullet weight, powder), (caliber, weight), caliber."""

    def __init__(self, files, filt=None):
        self.maps = [collections.defaultdict(collections.Counter) for _ in range(3)]
        for f in files:
            with open(f, newline="", encoding="utf-8") as fh:
                for r in csv.DictReader(fh):
                    if "caliber" not in r or not r.get("barrel_mm") or r.get("barrel_assumed") == "1":
                        continue
                    try:
                        b = float(r["barrel_mm"])
                        w = round(float(r["bullet_gr"]))
                    except (ValueError, KeyError):
                        continue
                    for m, k in zip(self.maps, ((r["caliber"], w, r["powder"]), (r["caliber"], w), (r["caliber"],))):
                        m[k][b] += 1

    def get(self, cal, grains, powder_name, handgun_data=False):
        for m, k in zip(self.maps, ((cal, round(grains), powder_name), (cal, round(grains)), (cal,))):
            c = m.get(k)
            if c:
                cands = [b for b in c if (b <= 400) == handgun_data] if handgun_data is not None else list(c)
                if cands:
                    return max(cands, key=lambda b: c[b])
        return None


# --- the books ---------------------------------------------------------------------------------------------------------------------------------
def read_csv(path):
    with open(path, newline="", encoding="utf-8") as f:
        return list(csv.DictReader(f))


def row_for(rec, cal, maker, btype, grains, powder_name, col_in, barrel_mm, assumed, kind, grams, fps, bar, primer="", material="", seen_len=None):
    key = (maker, btype, round(grains, 1), cal["G1"])
    if seen_len is not None and key in seen_len:
        length, source, tail = seen_len[key]
    else:
        length, source, tail = rec.bullet(maker, btype, grains, cal["G1"])
        if material == "lead" and source.startswith("estimate"):
            source = "estimate:lead"
        if seen_len is not None:
            seen_len[key] = (length, source, tail)
    return {"powder": powder_name, "caliber": cal["cipname"], "pmax_bar": cal.get("Pmax", ""), "bullet": f"{maker} {btype}".strip(), "bullet_gr": round(grains, 1),
            "bullet_dia_mm": cal["G1"], "bullet_len_mm": f"{length:.2f}", "len_source": source, "tail_type": tail, "col_mm": f"{col_in * IN:.2f}" if col_in else "",
            "barrel_mm": f"{barrel_mm:.0f}", "barrel_assumed": 1 if assumed else "", "twist_mm": "", "kind": kind, "charge_g": round(grams, 4),
            "velocity_ms": round(fps * FPS, 1), "pressure_bar": f"{bar:.0f}" if bar else "", "primer": primer, "gmaterial": material}


CARTRIDGES = {"10mm automatic": "10 mm Auto", "22 ppc": "22 PPC-USA", "223 remington service rifle data": "223 Rem.", "223 wssm": "223 Win. Super Short Mag.",
              "25 wssm": "25 Win. Super Short Mag.", "30 m1 carbine": "30 Carbine", "300 blackout": "300 AAC Blackout",
              "300 remington short action ultra mag": "300 Rem. SA Ultra Mag.", "300 remington short action ultra magnum": "300 Rem. SA Ultra Mag.",
              "300 ruger compact magnum": "300 RCM", "308 winchester service rifle": "308 Win.", "32 automatic": "7.65 mm Browning", "32 smith & wesson": "32 S&W",
              "32 smith & wesson long": "32 S.&W. Long", "32 winchester special": "32 Win. Spec.", "325 winchester short magnum": "325 WSM", "338 lapua": "338 Lapua Mag.",
              "338 ruger compact magnum": "338 RCM", "357 remington maximum": "357 Maximum", "38 smith & wesson": "38 S&W", "38 super automatic": "38 Super Auto",
              "380 automatic": "9 mm Browning court", "40 smith & wesson": "40 S.& W.", "44 russian": "44 S&W Russian", "44 smith & wesson special": "44 S&W Special",
              "44 special": "44 S&W Special", "45 automatic": "45 Auto", "45-70 government": "45-70 Govt.", "45-90 winchester": "45-90 WM",
              "460 smith & wesson magnum": "460 S&W Mag", "5.56mm nato": "223 Rem.", "5.7 x 28mm fn": "5.7 x 28", "50 action express": "50 AE", "50-70 government": "50-70 Govt.",
              "500 smith & wesson magnum": "500 S&W Mag", "505 gibbs": "505 Mag. Gibbs", "6.5 x 50mm japanese": "6.5 x 50 R",
              "6.5 x 54mm mannlicher-schoenauer": "6.5 x 54 Mannl. Sch.", "6.5 x 55mm swedish": "6.5 x 55 SE", "6.5 x 55mm swedish mauser": "6.5 x 55 SE",
              "6mm bench rest remington": "6 mm BR Rem.", "7 x 57mm mauser": "7 x 57", "7 x 64mm brenneke": "7 x 64", "7.5 x 55mm schmidt rubin": "7.5 x 55 Suisse",
              "7.62 x 39mm, m43": "7.62 x 39", "7.62 x 39mm russian": "7.62 x 39", "7.62 x 54r russian": "7.62 x 54 R", "7.65 argentine mauser": "7.65 x 53 Arg.",
              "7.65 x 53mm belgian mauser": "7.65 x 53 Arg.", "7.7 x 58mm japanese": "7.7 x 58", "7mm bench rest remington": "7 mm BR Rem.", "7mm mauser": "7 x 57",
              "7mm remington br": "7 mm BR Rem.", "7mm remington short action ultra mag": "7 mm Rem. SA Ultra Mag.",
              "7mm remington short action ultra magnum": "7 mm Rem. SA Ultra Mag.", "7mm shooting times westerner": "7 mm STW", "7mm wsm": "7 mm Win. Short Mag.",
              "8 x 57mm mauser": "8 x 57 IS", "8mm mauser": "8 x 57 IS", "9 x 18mm makarov": "9 mm Makarov", "9mm luger (9 x 19mm, 9mm parabellum)": "9 mm Luger",
              "9mm luger": "9 mm Luger", "45 acp": "45 Auto", "44 remington magnum": "44 Rem. Mag."}


def caliber_of(rec, name, rejects, why_prefix):
    plain = re.sub(r"\s*\((?:Rifle|Handgun) Data\)", "", name).strip()
    plain = re.sub(r"\s*\((?:T/C|Ruger|1895|Trap)[^)]*\)", "", plain).strip()
    plain = CARTRIDGES.get(plain.lower(), plain)
    cal = rec.caliber(plain) or rec.caliber(re.sub(r"\bRemington\b", "Rem.", plain)) or rec.caliber(re.sub(r"\bWinchester\b", "Win.", plain))
    if not cal:
        rejects.append({"book": why_prefix, "reason": "cartridge not in the records", "detail": name})
    elif not cal.get("G1"):
        rejects.append({"book": why_prefix, "reason": "record has no bullet diameter", "detail": name})
        return None
    return cal


def hornady(args, rec, barrels, rejects):
    loads = {}
    for r in read_csv(args.hornady_loads):
        loads[(r["cartridge"], r["page"], r["bullet_group"], r["powder"])] = r
    out, seen_len = [], {}
    for r in read_csv(args.hornady_ladder):
        base = (r["cartridge"], r["page"], r["bullet_group"], r["powder"])
        ld = loads.get(base)
        if not ld:
            rejects.append({"book": "Hornady 10th", "reason": "ladder without load row", "detail": "|".join(base)})
            continue
        cal = caliber_of(rec, r["cartridge"], rejects, "Hornady 10th")
        pw = powder(r["powder"])
        grains, fps, charge = num(ld["weight_gr"]), num(r["velocity_fps"]), num(r["charge_gr"])
        if not cal or not pw or None in (grains, fps, charge) or not 100 < fps < 5000 or not 0.2 < charge < 300 or not 15 < grains < 800:
            if cal and (not pw or None in (grains, fps, charge)):
                rejects.append({"book": "Hornady 10th", "reason": "powder or number unreadable", "detail": "|".join(base) + f" {fps} {charge}"})
            continue
        handgun = "(Handgun Data)" in r["cartridge"] or (r["section"] == "Handgun" and "Rifle Data" not in r["cartridge"] and "(" in r["cartridge"])
        barrel = barrels.get(cal["cipname"], grains, pw, True if "(Handgun Data)" in r["cartridge"] else (False if r["section"] == "Rifle" else None))
        if barrel is None:
            rejects.append({"book": "Hornady 10th", "reason": "no barrel length known", "detail": cal["cipname"]})
            continue
        btype = clean_bullet(ld["bullet"])
        out.append(row_for(rec, cal, "Hornady", btype, grains, pw, num(ld["col_in"]), barrel, True, "max" if r["is_max"] == "yes" else "table", charge * GR, fps, None,
                           seen_len=seen_len))
    return out


def lyman(args, rec, barrels, rejects):
    out, cast, seen_len = [], [], {}
    for r in read_csv(args.lyman):
        if r["status"] not in ("OK", "OK*", "REVIEWED"):
            rejects.append({"book": "Lyman 50th", "reason": f"status {r['status']}", "detail": r["load_id"]})
            continue
        cal = caliber_of(rec, r["cartridge"], rejects, "Lyman 50th")
        pw = powder(r["powder"])
        grains = num(r["weight_gr"])
        if not cal or not pw or grains is None:
            if cal:
                rejects.append({"book": "Lyman 50th", "reason": "powder unknown or no weight", "detail": f"{r['load_id']} {r['powder']}"})
            continue
        is_cast = bool(r["mold"]) or r["bullet"] == "Cast"
        variant_barrel = re.fullmatch(r"(\d+)in bbl", r["variant"])
        assumed = not variant_barrel
        barrel = float(variant_barrel[1]) * IN if variant_barrel else barrels.get(cal["cipname"], grains, pw, None)
        if barrel is None:
            rejects.append({"book": "Lyman 50th", "reason": "no barrel length known", "detail": cal["cipname"]})
            continue
        psi = r["pressure_unit"] == "PSI"
        text = r["bullet"]
        if is_cast:
            maker, btype, material = "Lyman", f"#{r['mold']} {r['alloy']} cast".strip(), "lead"
        else:
            maker = bullet_maker(text) or "Hornady"
            btype = clean_bullet(re.sub(r"^Jacketed\s+", "", text)) or "Jacketed"
            material = ""
            if re.search(r"plated|\bTMJ\b|\bFMJ\b", text) and maker == "Hornady" and not re.search(r"hornady", text.lower()):
                maker = "Speer" if "TMJ" in text else maker
        oal = num(r["oal_in"])
        for kind, g, v, p in (("start", r["start_gr"], r["start_fps"], r["start_pressure"]), ("max", r["max_gr"], r["max_fps"], r["max_pressure"])):
            gv, vv = num(g), num(v)
            if gv is None or vv is None or not 100 < vv < 5000:
                continue
            pv = num(p) if psi else None
            out_row = row_for(rec, cal, maker, btype, grains, pw, oal, barrel, assumed, kind, gv * GR, vv, pv * PSI if pv else None, material=material,
                              seen_len=seen_len)
            (cast if is_cast else out).append(out_row)
    return out, cast


def midway(args, rec, barrels, rejects):
    out, seen_len = [], {}
    for path in args.midway:
        for r in read_csv(path):
            if r["status"] not in ("OK", "OK*"):
                rejects.append({"book": "MidwayUSA", "reason": f"status {r['status']}", "detail": f"{r['cartridge']} {r['powder']}"})
                continue
            cal = caliber_of(rec, r["cartridge"], rejects, "MidwayUSA")
            pw = powder(r["powder"])
            grains, charge, psi, fps = num(r["weight_gr"]), num(r["charge_gr"]), num(r["psi"]), num(r["fps"])
            if not cal or not pw or None in (grains, charge, psi, fps) or not 100 < fps < 5000:
                if cal:
                    rejects.append({"book": "MidwayUSA", "reason": "powder or number unreadable", "detail": f"{r['cartridge']} {r['powder']} {r['charge_gr']}"})
                continue
            barrel = barrels.get(cal["cipname"], grains, pw, None)
            if barrel is None:
                rejects.append({"book": "MidwayUSA", "reason": "no barrel length known", "detail": cal["cipname"]})
                continue
            maker = r["bullet_maker"]
            btype = clean_bullet(r["bullet"])
            material = "" if r["construction"] in ("Jacketed", "Plated") else ("lead" if r["construction"].lower().startswith("lead") else "")
            out.append(row_for(rec, cal, maker, btype, grains, pw, num(r["col_in"]), barrel, True, "max" if r["is_max"] == "yes" else "table", charge * GR, fps, psi * PSI,
                               material=material, seen_len=seen_len))
    return out


def drop_existing(rows, files):
    """The rows that no existing file has: same caliber and powder, charge within 0.3 %, velocity within 0.1 %."""
    have = collections.defaultdict(list)
    for f in files:
        with open(f, newline="", encoding="utf-8") as fh:
            for r in csv.DictReader(fh):
                try:
                    have[(r["caliber"], r["powder"])].append((float(r["charge_g"]), float(r["velocity_ms"])))
                except (KeyError, ValueError):
                    pass
    new = []
    for r in rows:
        k = (r["caliber"], r["powder"])
        if any(abs(c - r["charge_g"]) <= 0.003 * c and abs(v - r["velocity_ms"]) <= 0.001 * v for c, v in have.get(k, ())):
            continue
        new.append(r)
    return new


def write(path, rows):
    with open(path, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, FIELDS)
        w.writeheader()
        w.writerows(rows)


def main() -> int:
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--hornady-ladder", type=Path)
    ap.add_argument("--hornady-loads", type=Path)
    ap.add_argument("--lyman", type=Path)
    ap.add_argument("--midway", type=Path, nargs="*", default=[])
    ap.add_argument("--outdir", type=Path, required=True)
    ap.add_argument("--existing", type=Path, help="sources/samples: its CSVs are dropped from the output where they have the same load")
    ap.add_argument("--data", type=Path, default=HERE.parents[2] / "data")
    args = ap.parse_args()
    args.outdir.mkdir(parents=True, exist_ok=True)
    load_powders(args.data)
    rec = Records(args.data)
    existing = sorted(f for f in args.existing.glob("*.csv")) if args.existing else []
    hornady_old = [f for f in existing if f.name == "hornady_samples.csv"]
    lyman_old = [f for f in existing if f.name in ("lyman_samples.csv", "lyman_cast_samples.csv")]
    rejects, report = [], []
    results = {}
    if args.hornady_ladder:
        results["hornady10_samples.csv"] = (hornady(args, rec, Barrels(hornady_old or existing), rejects), None)
    if args.lyman:
        j, c = lyman(args, rec, Barrels(lyman_old + [f for f in existing if f.name.startswith("speer14")] or existing), rejects)
        results["lyman50_samples.csv"], results["lyman50_cast_samples.csv"] = (j, None), (c, None)
    if args.midway:
        results["midway_samples.csv"] = (midway(args, rec, Barrels(existing), rejects), None)
    for name, (rows, _) in results.items():
        total = len(rows)
        new = drop_existing(rows, existing) if existing else rows
        write(args.outdir / name, new)
        report.append(f"{name}: {total} samples read, {total - len(new)} already in {len(existing)} existing files, {len(new)} written "
                      f"({len({r['caliber'] for r in new})} cartridges, {len({r['powder'] for r in new})} powders, {sum(1 for r in new if r['pressure_bar'])} with pressure)")
    with open(args.outdir / "rejects.csv", "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, ["book", "reason", "detail"])
        w.writeheader()
        w.writerows(rejects)
    c = collections.Counter((r["book"], r["reason"]) for r in rejects)
    report += [f"rejected {n}: {b} / {why}" for (b, why), n in sorted(c.items())]
    (args.outdir / "import_report.txt").write_text("\n".join(report) + "\n", encoding="utf-8")
    print("\n".join(report), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
