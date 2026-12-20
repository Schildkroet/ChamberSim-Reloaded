#!/usr/bin/env python3
"""Burnout experiments, batch 13. Output: <out>/exp_*.grtload (default jobs/).

The solver's burn law tail (phase 3) leaves 2..3 % of a slow powder unburnt at the muzzle even in a very long barrel,
the original burns out at about 550 mm (.223 Rem., Lovex D073.4, 25.3 gr, 52 gr bullet). The curves of the original show
a rising rate per bar towards z = 1, the solver's falls. This batch measures z(t), p(t) up to and after burnout on rifle
loads with slow powders, at two load ratios and with the barrel length as the variable (the original's 2000 point grid
stretches over the barrel: a long barrel gives a coarse grid, a short one cuts the burn off):
  bo_<caliber>_<powder>_r<ratio*100>_xe<mm>   realistic loads, barrel 150 ... 7620 mm
  bo_223_d0734_Ba0.6588_xe<mm>                 the load of the user's report (Ba 0.6588, 25.3 gr, 52 gr bullet)
The first job (exp_aa_warmup) only absorbs the original's empty-first-result glitch.
Needs a Release grt_compare (GRT_COMPARE or build/release/grt_compare): the charges are set by the load ratio."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import jobgen
from jobgen import base8, build, getv, load_ratios, setv
jobgen.OUT = sys.argv[1] if len(sys.argv) > 1 else jobgen.OUT

jobgen.CAL.update({"223": 33, "308": 129, "300wm": 118})
jobgen.POW.update({"d0734": 272, "varget": 202, "h4350": 156, "h1000": 139, "n560": 614, "n570": 629})
LOADS = {"223": ["d0734", "varget", "h4350"], "308": ["varget", "h4350", "n560"], "300wm": ["h4350", "n570", "h1000"]}
RATIOS = (0.6, 0.95)
BARRELS = (150, 300, 450, 550, 650, 800, 1000, 2000, 7620)
GRAIN = jobgen.GRAIN

pairs = [(c, p) for c, ps in LOADS.items() for p in ps]
ratios = load_ratios(pairs)
write = jobgen.Writer()
write("aa_warmup", base8)
n = 0
for c, p in pairs:
    key = f"{c}_{p}"
    if key not in ratios:
        print("skipped (probe not accepted):", key)
        continue
    for r in RATIOS:
        s, _ = build(c, p, r / ratios[key])
        for xe in BARRELS:
            write(f"bo_{c}_{p}_r{round(r * 100)}_xe{xe}", setv(s, "gun", "xe", xe))
# the report's load: .223 Rem., 52 gr bullet, Lovex D073.4 (Ba 0.6588), 25.3 gr
s, _ = build("223", "d0734", 0.9 / ratios["223_d0734"])
s = setv(s, "propellant", "Ba", 0.6588)
s = setv(s, "propellant", "mc", repr(25.3 * GRAIN))
for xe in BARRELS:
    write(f"bo_223_d0734_Ba0.6588_xe{xe}", setv(s, "gun", "xe", xe))
print(write.n, "jobs written to", jobgen.OUT)
