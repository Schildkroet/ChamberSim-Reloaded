"""Estimates the length of a bullet from its mass, diameter and type (for makers that publish no length).

The bullets of Berger, Nosler and Speer with published lengths (469) show that the effective density
(mass / (cross section x length)) depends mainly on the bullet class and a little on the caliber:

    class           effective density g/cm3         scatter (1 sigma)
    match (boat tail, VLD, hybrid, A-MAX, ...)   7.8 - 2.35 d      6 %
    hollow point                                 5.66 + 7.94 d     7 %
    fmj / total metal jacket                     8.15 + 0.44 d     6 %   (photos)
    soft point and other                         5.71 + 6.88 d    11 %
    lead (coated handgun bullets), by shape       RN 8.5, SWC 8.1, flat / truncated cone 9.0, hollow point 8.4, wadcutter 8.7   (4-8 %)
    hollow-point copper (TSX, E-Tip, ...)        6.65             -   (photos; 38 validated rifle records (gValid) 6.6)
    handgun copper (Barnes TAC-XP, XPB)          6.85             8 %  (the 9 validated handgun records, 2026-11-16)
    copper-polymer composite (Polycase ARX)      5.3              -   (from its weight equivalence, checked on published loads 2026-12-16)

with d in inch. The lead densities are measured: 63 H&N bullets (bullets_hn_photos.csv), the single standing bullet of the product photos of hn-sport.de with the
camera elevation (10 deg, as seen) and a scale factor (1.0256) fixed by a caliper measurement of one bullet (TC .458 300 gr HS: 20.0 mm) and the same
lead alloy density of all of them (measure_standing_bullet.py). They replace the earlier 10.3 (not validated), which made lead
bullets 15 % too short; the earlier length / width measurement of those angled photos (image_length.py) was too short as well. 2026-10-11: the product photos of grauwolf.net (about 1,400 bullets measured as length / width x diameter, image_length.py)
confirm the match, hollow-point and soft-point classes (photo / estimate 0.98, 1.01, 1.00) and show copper 20 % and fmj 7 % longer than the earlier
densities (8.0 and 8.7 + 0.47 d) gave; the two classes were rescaled. 2026-11-16: Barnes XPB, Lehigh (XD, ...) and Cutting Edge (Raptor, MAXI)
were estimated as lead-core bullets, about 20 % too short; XPB is in the validated handgun class, Lehigh and Cutting Edge take the copper density
without a validated record of their own (fits leave them out). Naturalis and MonoFlex are copper (validated records), "lead-free" as well. The estimate is uncertain by the scatter above; records made with it say so in `descr`.
"""
import math
import re

GRAIN_PER_G = 15.4324
# (name, regex on the text of the line and style, density a, density b); the first match wins
CLASSES = [
    # solid copper before lead ("lead-free"); not a bare "copper", which is also copper-plated lead (Berry's)
    # copper-polymer composite (Polycase ARX / RNP): its 74 gr 9 mm bullet takes the place of a 115 gr jacketed one, 0.64 x the jacketed
    # density; 82 Hodgdon loads (2026-12-16): velocity bias -8.7 -> -3.2 %, pressure -21.5 -> +3.3 % (4.5: -0.3 / +18.5, 6.0: -4.9 / -5.0)
    ("composite", r"\b(plycs|polycase|arx|inceptor)\b|copper[- ]polymer", 5.3, 0.0),
    ("copper handgun", r"\b(tac-?xp|xpb)\b|\bx[- ]?pistol", 6.85, 0.0),  # Barnes "X Pistole" = XPB (German listings)
    ("copper", r"\b(tsx|ttsx|lrx|cx|gmx|e-?tip|tac-?tx|vor-?tx|monoflex|naturalis|xd|xtreme defen[cs]e|raptor|maxi)\b|lehigh|cutting edge"
               r"|monolithic|all-copper|lead-?free|bleifrei|\b(ecx|fox|classic hunter|hasler|ariete|k[jd]g|gpa|sologne|aero)\b", 6.65, 0.0),
    ("lead", r"\b(lrn|lfn|wc|swc|lswc|rnfp)\b|wadcutter|round nose lead|lead", 8.9, 0.0),  # by shape: lead_density()
    ("fmj", r"fmj|tmj|total metal|full metal|metal jacket", 8.15, 0.44),
    ("match", r"hpbt|otm|vld|hybrid|match|boat|\bbt\b|a-?max|smk|\bsmk\b|lapua", 7.8, -2.35),
    ("hollow", r"jhp|hollow|\bhp\b|xtp|sjhp|\bjhc\b|\bshp\b", 5.66, 7.94),
    ("other", r".*", 5.71, 6.88),
]


def classify(text: str) -> str:
    t = text.lower()
    return next(name for name, pattern, _, _ in CLASSES if re.search(pattern, t))


def lead_density(text: str) -> float:
    """Effective density of a coated lead handgun bullet by its shape (measured on product photos, see above)."""
    t = text.lower()
    if re.search(r"\bl?wc\b|wadcutter|wc-?h?-?hb", t):
        return 8.7
    if re.search(r"swc", t):
        return 8.1
    if re.search(r"\bl?f[np]\b|\btc\b|\bltc\b|flat|\bw[lf]n\b|\blw[lf]n", t) and not re.search(r"rnfp|rn fp", t):
        return 9.0
    if re.search(r"\bhp\b|hollow", t):
        return 8.4
    return 8.5 if re.search(r"\bl?rn\b|round|rnfp|rn fp", t) else 8.4


def length_in(weight_gr: float, diameter_in: float, text: str) -> tuple[float, str]:
    """(length in inch, class)."""
    name = classify(text)
    a, b = next((a, b) for n, _, a, b in CLASSES if n == name)
    density = lead_density(text) if name == "lead" else a + b * diameter_in  # g/cm3
    mass_g = weight_gr / GRAIN_PER_G
    area_cm2 = math.pi * (diameter_in * 2.54) ** 2 / 4
    return mass_g / density / area_cm2 / 2.54, name
