# Accuracy

The solver has two main models (File > Settings > Solver, see the Solver model chapter of the README). The default **Physical Model** is fitted to published
load data of powder manufacturers; **GRT Original** is calibrated against reference runs of the original program. Neither
is the algorithm of any other program.

## Physical Model against published loads

Simulated with the project's powder records and compared with the manufacturers' tables (velocity, and measured peak pressure where
published). Every powder's burn values were fitted on 3/4 of the cartridges, the figures are for the **cartridges that were left out**
(every 4th cartridge).

*2026-10-17, current equations:* the physical model now uses the classical Lagrange gas-mass share (1/4), burns at the breech pressure,
corrects the seated ogive volume and no longer counts the free run twice in the gas volume. The 193 powders' Ba were refitted with the
form functions of the previous fit. Held-out cartridges (173 powders, 9,434 simulated loads, 6,822 with a measured pressure): velocity
**4.85 % rms**, peak pressure **16.51 % rms**, velocity gain from start to maximum load **0.957** of the published. Split by class:
rifle **4.56 % / 16.30 %**, pistol and revolver **5.87 % / 17.12 %** (velocity / peak pressure rms); shotgun loads use their own
model and are reported separately. The table below is the 2026-10-04 fit with the previous equations (it is kept for comparison); a
per-maker split of the current equations is still pending.

*2026-10-17, refit without outliers:* 369 published loads whose simulated pressure was more than 45 % off the published one (342 too high,
27 too low; probably misread or invalid, `analysis/filter_published_outliers.py`) were left out and Ba of the 173 fitted powders was refitted with
the form functions kept (`analysis/fit_physical_powders.py --fit ba --keep-form --limit-pressure --limit-margin 50`). Shipped records against
the cleaned published loads (the fit used all of them, so the figures are not held out; velocity / peak pressure rms): rifle **4.00 % / 13.85 %**,
pistol and revolver **7.16 % / 16.77 %**, velocity gain from start to maximum load **0.974**. On the cartridges that were left out in the earlier
fit (every 4th): rifle 4.22 % / 15.59 %, pistol 5.17 % / 17.18 %; before the refit 4.29 % / 15.76 % and 5.31 % / 17.34 %
(`analysis/compare_physical_published.py`).

*2026-10-18, start resistance per class:* an absolute engraving force and case-neck friction were tested against the fitted term (share x start
pressure over the bearing length) with every powder's Ba refitted for each variant. None improved both classes with one setting for all cartridges;
separate settings did: rifles share 1.2 x start pressure decaying over 2 mm, pistols and revolvers (C.I.P. table IV) 0.6 over the bearing length as
before. Against the published loads (all cleaned loads, velocity / peak pressure rms): rifle 4.00 / 13.85 % -> 4.00 / 13.13 %, pistol 7.15 / 16.86 % ->
7.13 / 16.66 %; on the cartridges left out in the earlier fit rifle 4.23 / 15.60 % -> 4.11 / 14.56 %. The agreement with the original program's
reference runs (table below) got worse: peak pressure mean 29.3 -> 39.5 %, max 96 -> 137 %. The numbers are in the Solver model chapter of
[SOLVER.md](SOLVER.md).

*2026-10-29, refit with the handbook data:* the published loads of the Hornady Handbook (10th ed.), the Lyman 50th and Lee's Modern Reloading were added to the sources and every file was combined into one load file per class (`scripts/data/loaddata/build_loads.py`: loads kept once, invalid ones dropped by range, energy, pressure and duplicate checks and by the simulated pressure more than 45 % off). Ba of the 187 powders with at least 20 loads was refitted with the form functions kept (`analysis/refit.sh`); 69 powders whose own loads improved by 0.1 point of velocity error or more, with the pressure not worse, were adopted, and 32 powders without physical values (22 new records and 10 that now have enough loads) were fitted. Against the cleaned published loads (80,953 rifle and 11,746 pistol and revolver loads; not held out; velocity / peak pressure rms): rifle 4.53 / 12.64 % -> 4.18 / 11.88 % for the full refit (shipped values with only the adopted powders are in between), pistol and revolver 8.20 / 16.40 % -> 7.93 / 16.08 %. The measured loads of data/measurements did not get worse (458 SOCOM N120 and DEVA N340 unchanged, DEVA RS40 closer: 1012 -> 997 m/s against 975 measured). The figures are higher than on 2026-10-17 because the new sources are less consistent with the older ones, not because the model changed. The table of the original program's reference runs below was brought up to date with the same commit.

*2026-11-02, Speer Reloading Manual #14 added:* 9,360 loads of the Speer manual (2007; rifle and handgun, no pressures) were added to the sources. A Ba refit without them adopts no powder (the shipped values are converged); with them 8 powders pass the adoption rule and were adopted: IMR SR 4759, Alliant Green Dot, Hodgdon H870 and Universal, IMR 4198, Accurate 1680 and No. 7, Vihtavuori N340 (Ba 2-14 % lower). Against the cleaned published loads including Speer #14 (86,905 rifle and 13,558 pistol and revolver loads; velocity / peak pressure rms): rifle 4.30 / 12.26 % -> 4.27 / 12.25 %, pistol and revolver 7.89 / 15.93 % -> 7.89 / 15.94 %; on the loads without Speer #14 unchanged (rifle 4.18 -> 4.17 %, pistol 7.82 -> 7.83 % velocity), on Speer's web data, which the fit did not use, rifle 5.08 -> 4.87 %. Measured loads: Beschussamt unchanged; DEVA N340 (9 mm Luger, three loads) velocity bias -0.2 -> -0.9 %, pressure bias +3.1 -> +0.3 %.

*2026-11-02, lead bullets:* projectile records and loads have a bullet material (`gmaterial`: empty = jacketed, `lead` = cast or swaged lead without a jacket). Against the cast-bullet loads of the Lyman Cast Bullet Handbook (3rd ed. 1980 and 4th ed. 2010, extracted from scans; the powders' Ba as fitted on the jacketed loads; loads more than 20 % off left out as misreadings) the model predicted the rifle loads too slow (-2.4 %) and their pressure too high (median +15.6 % on 62 loads with psi): less sliding friction than a jacket explains both, a lower engraving resistance does not. A lead bullet in a rifle cartridge now slides with 0.45 x the stress (`leadSlideFactor`, fitted on half of the cartridges and tested on the other: 7.38 / 7.10 % -> 5.96 / 6.28 % velocity rms; all rifle cast loads 7.24 -> 6.12 %, pressure median +15.6 -> +10.3 %). Pistol and revolver cast loads (about 650) gain nothing from any factor (the two halves disagree), their factor is 1. Shotgun: not concerned. Jacketed bullets and the reference runs of the original program are unchanged; 61 project records of unplated lead bullets (LRN, LSWC, LWC, "Lead", "Blei", ...) are marked.

*2026-12-03, pistol lead bullets:* the Lyman Reloading Handbook 50th edition (4,432 cast loads, 473 with psi) and the lead bullets of the MidwayUSA LoadMap ladders (2,962 loads with psi) gave pistol and revolver cast loads a consistent signal: with the jacketed sliding stress the model was too slow (MidwayUSA -4.2 %, Lyman -1.7 % velocity bias; rms 8.3 / 11.2 %). `leadSlideFactorHandgun` 1.0 -> 0.5: MidwayUSA 8.3 -> 7.4 % rms (bias -2.0 %), Lyman 11.2 -> 11.3 % rms (bias -0.1 %); pressure rms unchanged (16.1 / 19.6 %). Rifle (0.45) and shotgun unchanged: on the 50th edition's 2,187 rifle cast loads the factor is flat within 1 point (9.1 % rms, bias +2.8 %). All Lyman cast bullets have estimated lengths (no mould records), which limits the accuracy more than the factor. Jacketed bullets and the original's profile are unchanged.

Before = the constants until 2026-10-04, after = the constants of that date (the same fit on the same data, 106 powders,
about 42,000 loads of Hodgdon, Western, Lovex, Reload Swiss, Vihtavuori, ADI and Vectan):

| Published data | Held-out loads | Velocity: before → after (rms) | Peak pressure: before → after (rms) |
|---|---:|---:|---:|
| All powders with published pressures (84) | 6,939 | 5.47 % → 4.83 % | 14.8 % → 14.6 % |
| All powders without pressures (20: Vihtavuori, Vectan) | 3,119 | 3.17 % → 2.90 % | - |
| Hodgdon (IMR, Winchester, ...) | 2,022 | 6.19 % → 5.91 % | 15.3 % → 14.8 % |
| Western (Accurate, Ramshot) | 630 | 4.10 % → 3.11 % | 10.5 % → 10.8 % |
| ADI Powders (rifle and pistol) | 1,660 | 3.94 % → 3.33 % | 9.6 % → 10.8 % |
| Lovex | 104 | 2.80 % → 2.41 % | 12.3 % → 12.3 % |
| Reload Swiss | 152 | 5.77 % → 4.63 % | 15.5 % → 16.9 % |
| Vihtavuori (velocities only) | 1,372 | 3.16 % → 2.96 % | - |
| Shotgun loads (Hodgdon, Alliant, Vectan; 4,883 loads, original's constants) | | 2.9 % | 15.6 % |

The error no longer depends on the charge and the bullet: the velocity of start loads was 2.3 % too high and of maximum loads 1.7 % too low,
now +1.3 % and -0.9 %; the pressure bias of start and maximum loads fell from +4.0 / -2.3 % to +1.0 / -0.6 %; the trend of the velocity
error with the bullet mass (heavy bullets too fast) is gone. The remaining scatter (3-4 % in velocity) is that of the published tables
(lots, barrels, components) and cannot be removed by the model.

Single loads can deviate much more. Details of the method: `scripts/data/loaddata/README.md`.

*2026-10-08:* published velocity rises with the charge (start to maximum load) with an elasticity of 0.91 (19,000 load pairs of all
makers), the model had 0.66. Changing the ignition time (0.3 -> 0.1 ms), the burn-law pressure exponent (-0.15 -> -0.05) and the engraving
share (1.0 -> 0.6) and refitting all burn values lifts it to about 0.8: on the 41,000 published loads the velocity rms falls from 5.8 % to
5.4 %, the bias of start and maximum loads from +1.1 / -1.5 % to +0.4 / -0.7 %; the pressure rms rises from 16.7 % to 17.2 % (figures on
the fitted data, not held out; the table above is from before this change). Vectan and Lovex loads got slightly worse.

*2026-10-11:* the Physical Model's sliding friction now scales with the bullet's oversize over the groove diameter
(`slideInterference` 1.5: +1.5 % per percent of oversize; median oversize 0.2 %, 95 % of the bullets below 1 %). On the held-out cartridges
of 14,000 loads (burn rate refitted per powder) the velocity rms fell from 5.37 % to 5.26 % and the pressure rms from 18.01 % to 17.74 %.
After refitting all 157 powders' burn values on everything the gain is mixed: powders with pressures 5.66 % -> 5.42 % in velocity and
17.11 % -> 17.37 % in pressure, powders with velocities only 3.40 % -> 3.53 % (figures on the fitted data). The table above is from before
this change. Scaling the engraving resistance the same way made the fit worse and is not used (`engravingInterference` 0).

*2026-10-11, per-caliber burn rate for pistol and revolver cartridges:* the published loads of auto-loading cartridges (9 mm Luger, .40 S&W,
.45 Auto, .38 Super, 10 mm, 357 SIG) came out 4-7 % too slow and those of revolver cartridges 1-4 % too fast with one burn rate per powder.
`data/physical/calibers.json` (`analysis/fit_caliber_scales.py`) gives 15 calibers with at least 100 published loads their own factor on the
physical burn rate (0.93 - 1.21, 25 % of the fitted deviation is dropped as the factors of half the powders do not transfer fully); other
calibers keep 1. Fitted on half of the powders and tested on the other half: pistol velocity rms 7.95 % -> 7.28 %. Over all published loads
(fitted data, powders as before), split by class (velocity rms / bias, pressure rms / bias):

| Class | Loads | Before | After |
|---|---:|---|---|
| Rifle | 23,574 | v 3.97 % / -0.5 %, p 14.7 % / -2.8 % | unchanged |
| Pistol and revolver | 5,183 | v 8.54 % / -1.1 %, p 20.0 % / +1.9 % | v 7.75 % / -0.4 %, p 18.9 % / +3.4 % |
| Shotgun (own model, not affected) | 4,875 | v 6.2 % / -1.0 %, p 35.8 % / -15.8 % | unchanged |

What did not explain the pistol error (all tested with the burn rates refitted): start pressure (also per auto / revolver class), engraving,
sliding stress (also lower for lead bullets), ignition time, heat transfer, primer energy, gas inertia, the burn-law exponent, a gas leak at the
revolver's cylinder gap, a shift of the revolver barrel length and the bullet length estimates. The published tables themselves scatter by
5.9 % rms around a smooth trend of velocity over bullet mass and charge; 62 pistol and 38 rifle loads that are more than 15 % off their own
table (mostly solid-copper Lehigh XD and CEB bullets) are left out of the calibrations (`analysis/sample_filter.py`, `--drop-inconsistent`).

*2026-10-19, start pressure and per-caliber factors for rifle calibers:* on 32,867 published loads (adi, hodgdon, west, reload swiss, lovex, rws, alliant;
Ba refitted per powder) a higher start pressure does not help the weak groups. Small-bore rifle bullets (<= 5.8 mm): 400 bar 4.1 % -> 4.9 % velocity, 700 bar 7.8 %,
1200 bar 12.4 %, the pressure bias grows from +1.5 % to +9 / +26 / +48 %. Pistol and revolver (`handgunStartFraction` 0.15 / 0.3 / 0.45 / 0.6 x the permitted
pressure): velocity 7.4 / 7.4 / 8.1 / 9.0 %, pressure 19.4 / 17.2 / 20.4 / 26.1 %, so 0.3 stays. Fast powders in rifle calibers gain 0.2 points at 400 bar and lose at
more: not adopted. The offsets sit in whole calibers: .30 Super Carry -8 %, 300 Norma -7 %, 338 Norma -6 %, .33 Nosler -5 % (too slow), 17 Rem. +6 %, 45-70 +5 %, 257 Weatherby +5 %
(too fast). A factor on the burn rate per rifle caliber, fitted on half of the powders and tested on the other half (stock Ba): rifle velocity rms 3.79 -> 3.29 %, pressure
13.1 -> 12.6 % (bias -1.7 -> +0.8 %); the same kind of factor on the case volume gave 3.31 % but a worse pressure (13.3 %, bias +2.3 %), so the caliber records' volumes are not the
cause. The pistol factors fitted that way (7.51 % / 17.6 %) are no better than the shipped ones (7.38 % / 17.2 %), which stay. `calibers.json` now has 71 rifle entries
(at least 60 loads, 25 % of the deviation dropped, |factor - 1| >= 1 %). Against all loads with Ba refitted (factors fitted on the same loads): rifle 4.1 / 13.2 % -> 3.6 / 12.6 %,
pistol 7.4 / 17.2 % -> 7.4 / 17.0 %, all 4.8 / 14.1 % -> 4.5 / 13.6 % (velocity / pressure rms). Powder-and-caliber combinations with a consistent bias (60 of 1,107 with
at least 12 loads, e.g. Titegroup in 500 S&W / 480 Ruger / 44 Magnum -10 to -15 %, Accurate No. 5 / 7 / 9 in 357 Magnum +7 to +9 %, ADI AR22xx in 45-70 +9 %) hold 10 % of
the squared velocity error: scatter between powders and tables, not one fixable effect. Small-bore rifles with fast powders (237 loads) got slightly worse (5.1 -> 5.6 %).

*Bullet lengths of lead bullets (2026-10-11):* the length of a bullet fixes how deep it sits in the case and so the powder space (+1.5 mm = +1.9 % in
velocity, +16 % in peak pressure of a 9 mm Luger). The estimator assumed an effective density (mass / cross-section x length) of 10.3 g/cm3 for lead
bullets; measured on the product photos of hn-sport.de (the single standing bullet, camera elevation 10 degrees, scale fixed with a caliper
measurement of one bullet: TC .458 300 gr HS, exactly 20.0 mm) it is 8.1 - 9.0 g/cm3 by shape (round nose 8.5, semi-wadcutter 8.1, flat / truncated cone 9.0,
hollow point 8.4, wadcutter 8.7). Lead bullets were 15 % too short, the earlier measurements of the angled LOS photos 14 %. 63 H&N records are now
measured, the other estimated lead bullets use the new densities (`scripts/data/bulletdata/estimate_length.py`). Jacketed handgun bullets were already
right: 26 side views of hunting-sport.com give 8.8 +- 0.7 g/cm3, 1.5 % from the estimate. Effect on the 740 published loads with estimated lead bullets (burn rates
fixed): peak pressure bias -8.5 % -> +10 %, velocity unchanged (-4.5 %), and 77 loads no longer fit the case. With the right lengths the solver now
overshoots the pressure of deeply seated bullets: it counts everything seated in the case as a full cylinder, although the narrower nose of the bullet
is inside it (not corrected yet). The velocity shortfall of lead bullets (-4.5 %) is not a length effect.

*Velocity against barrel length (2026-10-26):* 11 published cut-down series with a known powder and charge (three 7 mm Rem. Mag. and two .338 Lapua Mag. of
Rifleshooter.com, six .223 Rem. of Hodgdon's 2026 laboratory test; 16 or 17 to 24 or 30 inches; collected by github.com/fbastin/tireur_reloaded, bullet lengths
estimated) give a measured exponent of v on barrel length of 0.211 on average; the Physical Model has 0.242, so it loses about 1 % more velocity at 16 than at 24 inches
(median error of v(L) / v(longest) 0.97 %, a fixed exponent of 0.167 gives 0.88 %). Absolute velocity at the longest barrel: -1 to +7.5 % (the .223 loads too fast). The
exponent is controlled by `heatTransferFactor` (more heat loss on a longer barrel flattens the gain): 1.0 gives 0.203 and 0.49 %. Compensated with `impetusFactor` and
with the burn rate refitted per powder on 24,000 published rifle and pistol loads it makes the fit worse: velocity rms 4.48 % -> 4.89 %, pressure bias +1.5 % -> +4.9 %,
start-load velocity bias +0.05 % -> -1.4 % (0.75: 4.79 % / +4.3 %). The published loads keep 0.5, so it stays; `kineticFactor` and `burnRateScale` have no effect in the
Physical Model, friction and spin none on the exponent. The simulated peak pressure does not change with the barrel length (Hodgdon's measured pressures scatter by 3-4 %
without a trend). Open: a heat loss that depends on time or gas temperature.

*2026-12-15, rifle burn exponent:* start loads were too high against their own table's maximum load (+1.5 %, Reload Swiss +8 %); the rifle
burnExponent was raised from -0.155 to -0.10 and Ba refitted. Held-out cartridges, velocity / peak pressure rms: rifle 4.52 / 12.77 % -> 4.53 /
12.92 % (pressure bias +0.9 -> +0.0 %), pistol and revolver 9.26 / 15.83 % -> 9.19 / 15.63 %; start-to-maximum velocity exponent 0.79 -> 0.84
(published 0.91), start-load pressure +1.5 -> +0.4 %. Details in [SOLVER.md](SOLVER.md).

## Against the original program's runs

<!-- accuracy:start -->
**GRT Original** (the model that reproduces the original program):

| Test set | Runs | Peak pressure: mean error | max | Muzzle velocity: mean error | max | Curve shape: mean deviation |
|---|---:|---:|---:|---:|---:|---:|
| Other cartridges (caliber sweep) | 28 | 1.9 % | 5.3 % | 1.7 % | 10.1 % | 6.2 % |
| Powders (40 powders, one cartridge) | 40 | 2.0 % | 8.0 % | 1.5 % | 6.8 % | 5.9 % |
| Charge, bullet weight, start pressure, case volume | 24 | 1.6 % | 5.2 % | 1.7 % | 4.4 % | 6.5 % |
| Barrel length, twist, Sebert factor | 6 | 0.4 % | 0.4 % | 1.6 % | 1.6 % | 6.6 % |
| Powder temperature | 27 | 0.5 % | 1.4 % | 1.6 % | 1.9 % | 6.5 % |
| Bullet friction | 12 | 0.9 % | 2.3 % | 1.1 % | 2.0 % | 5.2 % |
| Almost closed vessel (very heavy bullet) | 9 | 2.8 % | 7.2 % | 1.0 % | 2.4 % | 3.5 % |
| Fast powders (burn rate, step length, form function) | 22 | 1.4 % | 8.7 % | 0.6 % | 1.1 % | 3.8 % |
| Fast-powder probes on the 8x57 (Ba 1..8, form function, start pressure, gas, charge) | 14 | 2.4 % | 17.1 % | 0.7 % | 1.2 % | 3.5 % |
| Powder probes on a 9 mm Luger (Ba 1..32, form function, start pressure, gas, charge) | 34 | 6.1 % | 23.6 % | 1.7 % | 9.8 % | 9.3 % |
| Pistol and revolver loads with fast powders | 28 | 3.7 % | 10.5 % | 1.6 % | 5.1 % | 5.7 % |
| Slow powders at low pressure (9 mm Luger: bullet mass, barrel, charge, start pressure, ...) | 34 | 6.1 % | 14.3 % | 0.9 % | 10.7 % | 31.2 % |
| Bullet jump (0.25 ... 4 mm, 8x57 and 9 mm) | 18 | 3.1 % | 9.3 % | 1.7 % | 3.5 % | 5.5 % |
| Powder and start-pressure variations of the 8x57 (shotshell batch, flag off) | 12 | 2.4 % | 8.1 % | 1.0 % | 2.4 % | 7.0 % |
| Loading density (charge, case volume, powder density, Qex) | 22 | 3.6 % | 14.1 % | 1.4 % | 4.4 % | 6.8 % |
| Slow powders, barrel 150 ... 7620 mm, load ratio 0.6 / 0.95 (burnout batch) | 171 | 2.7 % | 11.3 % | 2.1 % | 21.6 % | 11.3 % |
| Other | 1 | 3.1 % | 3.1 % | 0.1 % | 0.1 % | 5.9 % |
| **All runs** | 502 | 2.9 % | 23.6 % | 1.6 % | 21.6 % | 9.6 % |

**Physical Model** (the default), for comparison: how far its results are from the same runs of the original. The Physical Model is not fitted to the original program but to published load data, so these deviations are differences between two models, not errors of the Physical Model (its accuracy against published loads is given below):

| Test set | Runs | Peak pressure: mean error | max | Muzzle velocity: mean error | max | Curve shape: mean deviation |
|---|---:|---:|---:|---:|---:|---:|
| Other cartridges (caliber sweep) | 28 | 69.5 % | 145.0 % | 13.7 % | 22.4 % | 48.6 % |
| Powders (40 powders, one cartridge) | 40 | 47.4 % | 112.6 % | 9.3 % | 29.6 % | 34.5 % |
| Charge, bullet weight, start pressure, case volume | 24 | 69.2 % | 147.1 % | 10.7 % | 22.0 % | 40.4 % |
| Barrel length, twist, Sebert factor | 6 | 69.9 % | 85.8 % | 10.7 % | 13.5 % | 39.9 % |
| Powder temperature | 27 | 67.3 % | 73.3 % | 10.9 % | 12.4 % | 38.9 % |
| Bullet friction | 12 | 71.4 % | 89.4 % | 9.7 % | 22.6 % | 45.3 % |
| Almost closed vessel (very heavy bullet) | 9 | 15.3 % | 39.0 % | 7.3 % | 24.1 % | 13.1 % |
| Fast powders (burn rate, step length, form function) | 22 | 19.7 % | 103.5 % | 2.2 % | 4.9 % | 16.9 % |
| Fast-powder probes on the 8x57 (Ba 1..8, form function, start pressure, gas, charge) | 14 | 19.1 % | 44.7 % | 2.3 % | 4.9 % | 13.2 % |
| Powder probes on a 9 mm Luger (Ba 1..32, form function, start pressure, gas, charge) | 34 | 48.9 % | 250.5 % | 6.6 % | 33.1 % | 32.3 % |
| Pistol and revolver loads with fast powders | 28 | 41.6 % | 110.7 % | 5.5 % | 15.1 % | 35.6 % |
| Slow powders at low pressure (9 mm Luger: bullet mass, barrel, charge, start pressure, ...) | 33 | 169.7 % | 338.9 % | 1.9 % | 28.8 % | 87.8 % |
| Bullet jump (0.25 ... 4 mm, 8x57 and 9 mm) | 18 | 45.8 % | 84.7 % | 8.3 % | 13.3 % | 30.0 % |
| Powder and start-pressure variations of the 8x57 (shotshell batch, flag off) | 12 | 60.6 % | 104.0 % | 8.4 % | 14.9 % | 38.8 % |
| Loading density (charge, case volume, powder density, Qex) | 22 | 57.1 % | 181.4 % | 7.4 % | 17.9 % | 34.4 % |
| Slow powders, barrel 150 ... 7620 mm, load ratio 0.6 / 0.95 (burnout batch) | 171 | 93.9 % | 156.8 % | 14.7 % | 52.6 % | 62.8 % |
| Other | 1 | 57.5 % | 57.5 % | 5.9 % | 5.9 % | 76.6 % |
| **All runs** | 501 | 73.4 % | 338.9 % | 10.0 % | 52.6 % | 47.5 % |

_Absolute deviations against 502 runs of the original program; updated 2026-12-16 with `tools/update_accuracy.py`. "Curve shape" is the rms relative pressure error along the barrel (where the pressure is above 5 % of its maximum). The charge-too-high rule matches the original for all tested loads._
<!-- accuracy:end -->

Unusual loads, other powders and other cartridges than the ones tested can deviate more. The known weak spot is
slow powders at low pressure (below about 150 bar, for example a slow powder with a small charge in a pistol case):
the original burns more slowly there than this model, and the curve shape is off. Loads with a very early second
transition (z2 below about 0.5) and start pressures above about 400 bar are also not covered well.

**Shotgun loads** (caliber with *Shotshell* = yes) use their own model terms: the wad and the shot column are the
projectile, the plastic wad seals the bore, and the powder space and the friction of wad and shot are fitted to 64
published shotgun loads, not to the original program: the 50 loads of the Vihtavuori Reloading Guide (12/76, lead and
steel shot; four maximum loads of this older edition are lower in the 2020 tables, see `scripts/data/loaddata/README.md`), two Reload Swiss loads (12/70, RS12 / RS20) and 12 loads of the Hodgdon Reloading Data Center (12/70,
Universal and W244); the last 14 with measured pressure. The published velocities are measured 1-3 m in front of the
muzzle and converted to the muzzle with the air drag of the pellets. Result: muzzle velocity typically 5-7 % low (up
to 15 %); pressure right on average, but **up to 30 % too high or too low depending on the powder** (the powders'
models were made for rifles and handguns; Universal and RS12 come out high, W244 and Nitro 100 low). With the project's records of shotgun powders
(lot "shotshell", their burn rates fitted to 5,059 loads of the Hodgdon Reloading Manual, the Alliant Reloader's Guide and the Vectan catalogue: 12, 16 and 20 gauge, 21 - 42 g of lead shot) the error against these loads is
2.9 % rms in velocity and 15.6 % in pressure over 4,883 loads (Hodgdon 2.9 % / 17.6 %, Alliant 2.8 % / 13.5 %, Vectan 2.9 % / 11.8 %). Even a model that knew the wad and the primer of every load
would still be 12 % off in pressure: it varies with them, which the model does not know. Almost all of these loads are 12 gauge 2 3/4"; the few 20 gauge loads come out 16 % low in pressure, the 16 gauge ones 26 % high. For comparison,
the original program with the same 50 Vihtavuori loads: velocity +3 % on average (typically 4.8 % off) - closer - but
pressures of the maximum loads up to 1800 bar, where the guide's loads are pressure-tested within the CIP limit of
1050 bar (its shotshell setting changes little). Always check a shotgun load against the powder maker's data.

*2026-10-29, shotshell refit:* with the IMR Reloader's Guide (2004) and the 2017 Alliant guide the shotshell load file has 6,587 loads (the load pipeline had merged loads that differ only in wad, primer or shot weight; fixed). IMR 700-X, 800-X, SR 4756, Winchester WSL, Hodgdon WSF and Alliant e3 got their own shotshell records (their rifle records were 10-30 % low in velocity and 35-60 % low in pressure on shotshell loads). Over the 6,472 loads that can be simulated (12, 16, 20 and 28 gauge and 10 gauge, no .410): velocity 3.5 % rms, peak pressure 16.4 % rms (before: 7.7 % / 27.7 %, nearly all of it from those six powders; the other records are unchanged). Winchester W571 (42 loads, 10 % low in velocity) has no shotshell record yet. Enter a shotgun load like this, the fit depends on it:

- *Projectile*: mass = shot + wad (about 2.5 g for a plastic wad), length = height of the shot column
  (shot weight / (shot density x 0.62) / bore area) + height of the wad, diameter = bore diameter;
- seated completely inside the hull: *Cartridge Overall Length* = hull length, *Seating depth* = projectile length;
- *Initial Gas Pressure* (start pressure) = crimp release, about 20 bar.

A shotshell load also has the choices **Shotshell Hull**, **Shotshell Wad** and **Shotshell Primer** (Cartridge tab, below *Shotshell*; "not specified" = the
model's average). They matter: at the same velocity the pressure of published loads varies with the shell brand and type by about +-20 % (Remington STS
and Winchester AA hulls give the highest pressures, Federal Gold Medal the lowest), with the wad by +-15 % and with the primer by +-10 %, and the model does not
know them. Every kind offers three **groups** of similar parts: low-, medium- and high-pressure shells, wads or primers; the tooltip of a group lists its individual parts
(7 shells, 29 wads, 8 primers) and the correction it applies. Every group has two factors on the model (powder space and gas energy; `data/shotshell/parts.json`,
fitted by `analysis/fit_shot_factors.py` to 5,000 published loads of Hodgdon, Alliant and Vectan). On loads that were left out of the fit, naming the three groups
reduces the pressure error from 16.1 % to 10.6 % (velocity 2.9 % -> 2.8 %); with all individual parts it would be 10.3 %, with the shell group alone 12.0 %.
Crimp type is not in the tables (Vectan's are all fold crimps); paper hulls only in Alliant's (Federal Gold Medal paper). A file that names an individual part is
moved to the group of that part when it is opened.
