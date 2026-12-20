#!/usr/bin/env python3
"""Turns the reloading data PDFs of Speer (speer.com > Reloading > Rifle Data / Handgun Data) into fit samples (CSV).

    speer_extract.py dir_with_pdfs [-o speer_samples.csv]       (needs pdftotext)

One PDF per cartridge and bullet (the file name and title: "270 Winchester with 130 gr Spitzer SP Hot-Cor"): case length, maximum and tested cartridge
length, test firearm and barrel length in the header, a table of the Speer bullets that share the data (part number, weight, tested cartridge length, BC,
sectional density), and per powder the start and the maximum load with velocity (case and primer named; "C" behind a charge = compressed, ignored). The
bullet of the title is the sample's bullet (a project record of Speer gives its length, else it is estimated); no twist and no pressures. The PDFs are
downloaded from the iframe pages reloadingdata.speer.com/SpeerReloading/Rifle and /Handgun (`var recipeJson`, field `pdf_url`)."""
import argparse
import csv
import re
import subprocess
import sys
from pathlib import Path

from samples_common import Records  # noqa: E402

GR = 0.06479891
IN = 25.4
CARTRIDGES = {"5.56x45mm NATO": "223 Rem.", "223 Winchester Super Short Magnum": "223 Win. Super Short Mag.", "280 Remington (7mm Remington Express)": "280 Rem.",
              "6.5x55 Swedish (Military Actions)": "6.5 x 55 SE", "6.5x55 Swedish (Strong Commercial Actions)": "6.5 x 55 SE", "6.8MM REMINGTON SPC": "6.8 mm Rem. SPC",
              "7.62X39MM": "7.62 x 39", "7MM MAUSER (7X57MM)": "7 x 57", "45-70 Government (Lever Actions)": "45-70 Govt.", "45-70 Government (Trap-Door Actions)": "45-70 Govt.",
              "380 Automatic": "9 mm Browning court", "257 Roberts +P": "257 Roberts", "32 Winchester Special": "32 Win. Spec.", "325 Winchester Short Magnum": "325 WSM",
              "338 Ruger Compact Magnum": "338 RCM", "7mm Mauser (7x57mm)": "7 x 57", "460 S&W Magnum": "460 S&W Mag.", "500 S&W Magnum": "500 S&W Mag.", "40 Smith & Wesson": "40 S.& W.",
              "41 Remington Magnum": "41 Rem. Mag."}
BULLET = re.compile(r"\b[0-9A-Z]{4,14}\s+(?P<gr>\d{2,3}(?:\.\d)?)\s+(?P<col>\d?\.\d{3})\"?\s+0?\.\d{3}\s+0?\.\d{3}\s*$")
LOAD = re.compile(r"^\s*(?P<powder>\S.*?)?\s{2,}(?P<case>\S+(?: \S+)?)\s{2,}(?P<primer>[A-Za-z.]+(?: [A-Za-z0-9.-]+){1,2}?)\s+(?P<g0>\d+\.\d)(?: [A-Z])?\s+(?P<v0>\d{3,4})\s+"
                  r"(?P<g1>\d+\.\d)(?: [A-Z])?\s+(?P<v1>\d{3,4})\s*$")


def powder_name(raw: str) -> str:
    """Speer's spelling -> the name the other sample files use."""
    name = re.sub(r"\s+", " ", raw.replace("®", "").replace("™", "")).strip()
    name = re.sub(r"\s*\(reduced load\)", "", name, flags=re.I)  # a reduced load is a load of the same powder
    name = re.sub(r"^(?:Vi\w*)(?: avouri)?\s*(?=N|3N)", "Vihtavuori ", name)
    name = re.sub(r"^H(\d{3,4}\w*)$", r"Hodgdon H\1", name)
    name = re.sub(r"^Alliant Power[ -]?Pro (\d{3,4})-?(\w+)$", r"Alliant \1-\2", name)
    name = re.sub(r"^Alliant BE ?-?86$", "Alliant BE-86", name)
    name = re.sub(r"^Alliant Reloader", "Alliant Reloder", name)
    name = re.sub(r"^Hodgdon (\d{4})$", r"Hodgdon H\1", name)
    name = re.sub(r"^Winchester (\d{3})$", r"Winchester W\1", name)
    return {"Alliant Power Pro Varmint": "Alliant Varmint", "Hodgdon BL-C2": "Hodgdon BL-C(2)", "Hodgdon Lil Gun": "Hodgdon Lil'Gun", "Hodgdon SUPERFORMANCE": "Hodgdon Superformance", "Hodgdon BL-C(2)": "Hodgdon BL-C(2)", "Hodgdon CFE": "Hodgdon CFE 223",
            "Accurate MagPro": "Accurate Magpro", "Winchester AutoComp": "Winchester AutoComp"}.get(name, name)


def read(pdf: Path):
    """(cartridge, bullet text, grains, barrel in, [cartridge length in of the bullet table], [(powder, primer, g0, v0, g1, v1)])"""
    text = subprocess.run(["pdftotext", "-layout", str(pdf), "-"], capture_output=True, text=True, check=True).stdout.replace("\f", "")
    title = re.sub(r"-\s+", "-", re.sub(r"\s+", " ", text.split("Max Case Length")[0])).strip()
    cartridge, _, rest = title.partition(" with ")
    bullets = [b for line in text.splitlines() if (b := BULLET.search(line))]
    cols = [float(b["col"]) for b in bullets]
    m = re.match(r"(\d+(?:\.\d)?)(?: gr)?\s+(.*)$", rest)
    if not (m and float(m[1]) >= 20) and bullets:  # "6mm Spitzer BTSP": the weight is in the bullet table
        m = None
    weight = float(m[1]) if m else (float(bullets[0]["gr"]) if bullets else 0.0)
    barrel = re.search(r"Barrel Length:[ \t]*([\d.]+)", text)
    loads, pending = [], ""
    for line in text.splitlines():
        line = line.rstrip()
        if load := LOAD.match(line):
            powder = load["powder"] or pending
            pending = ""
            if powder:
                loads.append([powder.strip(), load["primer"], float(load["g0"]), float(load["v0"]), float(load["g1"]), float(load["v1"])])
        elif re.fullmatch(r"\s*[A-Za-z][A-Za-z0-9 .'&-]*-", line):  # the first part of a powder name that wraps
            pending = line.strip()
        elif loads and re.fullmatch(r"\s{10,}[A-Za-z0-9]+", line) and loads[-1][0].endswith("-"):
            loads[-1][0] += line.strip()
    return cartridge, (m[2] if m else rest), weight, float(barrel[1]) if barrel else None, cols, loads


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("pdfs", type=Path)
    ap.add_argument("-o", "--output", type=Path, default=Path("speer_samples.csv"))
    ap.add_argument("--data", type=Path, default=Path(__file__).resolve().parents[3] / "data")
    args = ap.parse_args()
    records = Records(args.data)
    out, miss, powders = [], {}, set()
    for pdf in sorted(args.pdfs.glob("*.pdf")):
        title, btype, grains, barrel, cols, loads = read(pdf)
        cal = records.caliber(CARTRIDGES.get(title, title))
        barrel = barrel or 24.0  # a few PDFs leave the firearm and the barrel blank: the rifle barrel of the others
        if not (cal and cal.get("G1") and cols and loads and grains):
            miss[pdf.name] = f"{title}: no caliber, diameter, cartridge length, weight or loads"
            continue
        btype = re.sub(r"[®™]", "", btype).strip()
        length, source, tail = records.bullet("Speer", btype, grains, cal["G1"])
        for powder, primer, g0, v0, g1, v1 in loads:
            name = powder_name(powder)
            powders.add(name)
            for kind, ch, v in (("start", g0, v0), ("max", g1, v1)):
                sample = {"powder": name, "caliber": cal["cipname"], "pmax_bar": cal.get("Pmax", ""), "bullet": f"Speer {btype}", "bullet_gr": grains,
                          "bullet_dia_mm": cal["G1"], "bullet_len_mm": f"{length:.2f}", "len_source": source, "tail_type": tail, "col_mm": f"{cols[0] * IN:.2f}",
                          "barrel_mm": f"{barrel * IN:.0f}", "twist_mm": "", "kind": kind, "charge_g": round(ch * GR, 4), "velocity_ms": round(v * 0.3048, 1),
                          "pressure_bar": "", "primer": primer}
                if sample not in out:
                    out.append(sample)
    with open(args.output, "w", newline="", encoding="utf-8") as f:
        w = csv.DictWriter(f, list(out[0].keys()))
        w.writeheader()
        w.writerows(out)
    print(f"{len(out)} samples -> {args.output}", file=sys.stderr)
    print("files skipped:", *(f"{k}: {v}" for k, v in miss.items()), sep="\n  ", file=sys.stderr)
    print("powders:", ", ".join(sorted(powders)), file=sys.stderr)
    return 0


if __name__ == "__main__":
    sys.exit(main())
