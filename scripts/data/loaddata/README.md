# Propellant models from published load data

Manufacturers publish load tables: charge, bullet, cartridge length, barrel, velocity (and sometimes pressure). That is
the data of the Measurements tab, so a propellant model can be fitted to it without own shooting.

1. `vv_extract.py N150 -o vv_N150.csv` reads Vihtavuori's reloading database (the JSON file behind the reloading data
   tool of vihtavuori.com) and writes one sample per start load and per maximum load of the powder. Cartridges and
   bullets are matched to the project's records (`data/calibers`, `data/projectiles`); a bullet that is not there gets a
   length from `scripts/data/bulletdata/estimate_length.py`. The case capacity is the (estimated) value of the caliber record.
2. `csr_fitdata vv_N150.csv --params Ba` fits the model values (`--help` lists the options: start values, fitted
   values, pressure assumption, `--holdout` calibers that are only evaluated, `--out` for a record file).

Experience with N150 (920 samples, 34 cartridges):

| Fit | Velocity error (rms) |
|---|---|
| generic start values (Ba 0.6, a0 1.2, z1 0.45, z2 0.8) | 4.3 % |
| Ba fitted (0.578) | 3.97 % |
| Ba fitted on other cartridges, evaluated on 308 Win., 30-06, 6.5 Creedmoor, 260 Rem. | 3.4 % (Ba 0.581) |
| Ba, a0, z1, z2 fitted | 3.7 % (a0 runs to 0: velocities do not determine the form function) |

The load tables contain no pressures. A form function needs pressure data, so only Ba is determined well. The scatter of
3-4 % comes from the table data and the inputs that a table does not give (case capacity of a fired case, bullet length).
`Qex`, `k` and the densities stay at the start values: take them from the manufacturer's safety data sheet.

## Quality of the samples

The published tables scatter by about 5.9 % rms (velocity) around a smooth trend over bullet mass and charge within one cartridge, powder and load kind;
`analysis/sample_filter.py` drops the loads more than 15 % off that trend (62 pistol and 38 rifle loads, mostly solid-copper Lehigh XD and CEB bullets whose
published velocities contradict their weights): `analysis/scan_physical.py --drop-inconsistent 0.15`, and the fits of the caliber factors
(`analysis/fit_caliber_scales.py`) use it. The bullet length in a sample row comes from the projectile records (`database`) or, estimated, from
`scripts/data/bulletdata/estimate_length.py` (lead bullets by shape, measured on product photos); the length decides the seating depth and with it the powder
space, so it matters most for pistol cartridges (+1.5 mm = +16 % peak pressure of a 9 mm Luger).

### Implausible loads (`analysis/check_published_loads.py`)

Independent of the solver, the script flags loads that cannot be right: velocity, charge, bullet mass or lengths out of range; muzzle energy per powder energy
(Qex 4000 J/g) above 0.55 or far below a working load; start load above the maximum load of the same bullet and powder; the same load twice with velocities
more than 10 % apart; velocity off the trend of its table (`sample_filter.py`). Result on the 52,775 rifle and handgun loads of `sources/samples/by_maker`
(2026-10-27): 341 flagged (0.6 %). Most of them (136) are charges that the table gives in grains and the extraction read as grams (Bullseye 7.0 "g" in a .45 Colt,
N110 17.0 "g" in a .303 British): divided by 15.4324 they sit on the velocity trend of their table (135 of 136 within 15 %), and the solver, which rejects all 136 as
"charge too high", simulates 102 of them with a median velocity error of 5.6 %. The script converts these instead of dropping them and drops 8 loads it cannot
repair; `--apply-hard` writes the copies to `--out` (e.g. `sources/samples_checked`; the sample files stay untouched) and `flagged.csv` lists every flag.
"Start load above maximum" (106 loads) is only a soft flag: such loads simulate as well as the rest, only the table is odd. The trend flags (95 loads) are real
problems (handgun loads: 61 % more than 25 % off the physical model, rifle 8 %). A published pressure far above the permitted one is not a flag: hot handgun
loads reach 1.9 x the C.I.P. value (.45 Colt for Ruger guns), rifle tables stay within 1.11 x. The pressure filter against the simulation is
`analysis/filter_published_outliers.py`.

## Independent values for the powder record

Vihtavuori publishes a technical table per powder (industrial products brochure 2022, `vv_powder_data.csv`): relative burn rate
(N110 = 100, manometric bomb), grain length and diameter, bulk density, energy content in J/g and the nitroglycerine content of the
N500 series. The records use the **energy content as Qex** and the **bulk density as pcd** (the brochure states for N565 an
"energy content of 4000 J/g"). Fitted with these values, the velocity error is a little smaller than with generic ones
(3.9 % instead of 4.2 % mean) and no sample is rejected for a charge that does not fit the case.

Not published: k and the material density pc (typical values 1.23 and 1580 kg/m3 for nitrocellulose powders) and the form function
(a0, z1, z2). The grain geometry does not determine the form function of this model (its phases are calibrated shapes, and
powders with the same grains but different coatings burn differently), so `vv_fit_all.py --form` tries candidates while Ba is
fitted for each powder. Mean velocity error over the 16 rifle powders: a0 = 0, z1 = 0.3, z2 = 0.6: 3.92 %; 0 / 0.2 / 0.6: 3.94 %;
0 / 0.4 / 0.7: 3.95 %; 1.2 / 0.45 / 0.8: 4.17 %; 2.5 / 0.3 / 0.8: 4.15 %; 2.5 / 0.6 / 0.9: 4.43 %. The data hardly decide, the records
use the best, a0 = 0, z1 = 0.3, z2 = 0.6. Pressure data would be needed to determine the form function.

Plausibility check: Ba divided by the published relative burn rate is nearly constant for the N130-N170 series (0.0137-0.0155).

`vv_fit_all.py --table vv_powder_data.csv --form 0,0.3,0.6` fits all 29 powders (`vv_fits.csv`); `vv_to_json.py` writes the records of the
powders with at most 12 % error from at least 40 samples (`--max-rms`, `--min-samples`; 26 powders). The pistol and double-base powders fit worse
(8-12 % for N320 - N350 and 3N37) because of the model at low pressure: their `Qlty` is low (0.05-0.15). Not written: N310 (36 samples, 22 %),
N32C (10) and 20N29 (18).

## Lovex and Reload Swiss (with pressures)

Both publish measured pressures with every load, so `csr_fitdata --use-pressure` fits velocities and pressures (the CSV column
`pressure_bar`; weight `--pressure-weight`, default 0.5).

- `lovex_extract.py guide.pdf` reads the rifle tables of Explosia's LOVEX Reloading Guide 2019 (`pdftotext -layout`): per cartridge
  barrel and case, per bullet maker, type, mass and cartridge length, per powder the recommended and the maximum load with V5 velocity
  and the pressure of the maximum load. 1068 samples of 11 rifle powders.
- `rs_extract.py` reads the loading data page of reload-swiss.com. The table is embedded in the page's Nuxt state (a minified function
  whose arguments are the values); the script decodes it without running any script. 2002 samples of 14 RS powders, start and maximum
  load with pressures.
- `rs_pdf_extract.py guide.pdf` reads the Reload Swiss Ladedaten-Guide 2025 (DE/EN, `pdftotext -layout`, one line per load; rifle and handgun
  tables, older rows without pressures or start load). 3,092 samples, 14 powders; the web page and the guide overlap in about 760 loads (the
  velocities and pressures agree), the rest is new (calibers such as 45 ACP, 9 mm, 6 BR Norma, 7 x 64). Both files are merged without
  duplicates into `sources/samples/rs_samples.csv` (3,933 samples) and fitted together (2026-10-10).
- `rs_powder_data.csv`: type, explosion heat, bulk density and grain size of the 14 RS powders from Reload Swiss's data sheets
  (reload-swiss.com/Reload Swiss/Produkte/RSxx/RSxx-EN.pdf: all single-base, 3200-4350 J/g, 320-1000 g/l).
  `published_fit.py --table rs_powder_data.csv` uses them instead of the typical values; refit 2026-12-14 with
  `--maker ReloadSwiss --max-rms 25 --write --overwrite`, physical Ba refitted with the form kept (`refit.sh` "ba" step, RS powders only).
- Web page read again 2026-12-14 (`sources/pdf/rs_loading_data_page.html`, the German and English pages are the same): 58 rows not in
  the samples (308 Win. with RS40 / 50 / 52 and Lapua TRX, MaxRange, Thac EDH; 44-40 Win. with RS12 / 14 / 20), 8 rows only renamed
  ("Barnes SBT" -> "Barnes TTSX BT", replaced). Added to `rs_samples.csv` (3,937 samples); records refitted, physical Ba refitted and
  judged per powder (`adopt_report.py`): only RS36 adopted, the others keep theirs (their `"record"` updated to the new record Ba).
- 2026-12-15: the same page compared again row by row (same powder, cartridge, kind, bullet weight within 1 gr, charge within 0.011 g
  or 0.5 %, velocity within 2 m/s): 103 rows were still missing (mostly the start or the maximum load of a pair whose other half came
  from the guide), added to `rs_samples.csv` (4,040 samples). Records refitted; physical Ba refitted on the RS powders only (`refit.sh` with
  `P.txt` cut down to the RS powders and `Q.txt` empty: an empty group is skipped); RS20 and RS24 were adopted, then
  restored (2026-12-16: their maximum loads read 5-7 % low in pressure).
- 2026-12-17: the RS extractors now preserve provenance (`fill_pct`, `e5_J`, `case_maker`, `primer`, `primer_type`, `source`,
  `source_ref`, `page`, `extracted`) and normalise powder names. `rs_merge.py` merges the web page (`rs_extract.py`, 2178 samples)
  and the 2025 guide (`rs_pdf_extract.py`, 3165 samples) into 3700 rows while keeping start/max pairs. `rs_subset.py` builds the
  strict validated subset: only cartridges with a calibrated record, a unique validated lead-core jacketed bullet (`gValid`, no
  construction flag), database bullet length, valid primer/geometry/units, no contradictory duplicates and no model-based
  outlier removal. Result: 526 clean rows (487 rifle, 39 pistol) and 3174 removed rows with reasons; only RS50-RS80 have >= 40
  loads (RS12-RS40 are insufficient). `rs_validate.py` checks the subset and reports per-powder, per-primer and held-out
  metrics. Candidate record fits (`published_fit.py`), physical fits (`fit_physical_powders.py`, both fitted form and fixed
  form) and the RS refit of `primers.json` were compared with the shipped values on held-out cartridges: the physical
  candidates adopted 0 of 7 powders, the record candidates were mixed with no consistent improvement, and the primer refit
  worsened held-out pressure, so no RS record, physical or primer values were adopted. `rs_clean.csv`, `rs_removed.csv`,
  `rs_summary.txt`, `rs_manifest.json` and `rs_validation.txt` are local outputs under `sources/loads/`.
- `barnes_pdf_extract.py dir` reads the load data PDFs of barnesbullets.com/load-data (download them first, one per cartridge; `pip install pymupdf
  opencv-python-headless`): per cartridge case, primer, barrel and twist, per bullet weight, type and cartridge length, per powder the starting and
  the maximum load with velocity (no pressures; two layouts, the older one with a picture of each bullet). The picture's silhouette gives the bullet
  length (`barnes_lengths.csv`, the widest section is the diameter). 3,904 samples of 56 cartridges; the muzzleloader PDF and 10 cartridges that are
  not in the records (22 / 25 Creedmoor, 28 Nosler, 338-06, ...) are skipped. Bullets that share a table get its loads once.
- `hn_extract.py catalogue.pdf` reads the load tables of the H&N bullet catalogue (H&N Geschossprogramm, 15th edition, lhs-germany.de; pages 10-13 handgun "ideal loads",
  16-17 reduced rifle loads): one load per row with powder, charge, cartridge length, primer and V0, but **no barrel length** (only the test weapon's name; assumed 120 mm
  handgun, 600 mm rifle) and no pressures; the rows count as start loads. 139 samples of 35 powders, bullets of H&N (measured lengths from the project records). Too few
  samples per powder for new records (the largest: N110 24, HP-38 14); they add to the caliber and primer fits.
- `geco_extract.py rifle.pdf handgun.pdf` reads the reloading data of GECO (geco-ammunition.com > Service > Downloads, `GECO_Reloading-Data_CFR_DE_23.pdf` and `GECO_Reloading-Data_P_R_DE.pdf`):
  numbered loads with cartridge, GECO bullet, powder (Rottweil, Vihtavuori, Reload Swiss), maximum and minimum charge, primer, case, cartridge length and the velocity v3 at
  the maximum charge (3 m in front of the muzzle, taken as V0). No barrel length (assumed 120 mm handgun, 600 mm rifle) and no pressures; only the maximum load has a
  velocity, so every load is one `max` sample. The words are read by their position (`pdftotext -bbox`), the text order of the PDF is scrambled; the rifle table repeats
  some loads (rows 75-87 = 51-67). 103 samples of 13 powders (83 rifle loads of R901-R907, 20 handgun and rifle loads of N110, N320-N340, RS20-RS30); bullets of GECO
  (lengths from the project records). The current powder values reproduce the rifle loads with 4.0 % rms (bias +1.8 %, 83 loads), the handgun loads that can be simulated
  with 6.0 % rms (bias -5.1 %, 7 loads).
- `federal_fetch.py` downloads and `federal_extract.py dir` reads the reloading data PDFs of Federal Premium (federalpremium.com > Reloading Data > Rifle / Handgun; the pages
  load an iframe whose JSON lists the PDFs): one PDF per cartridge and bullet (Trophy Bonded Tip, Edge TLR, Terminal Ascent, Syntech TSJ), header with barrel length (24 in
  rifle; 4 / 5 in handgun), tested cartridge length, per powder the start and the maximum load with velocity (Federal case and primer), no pressures, no twist. Two layouts, powder names that
  wrap onto a second line or are misspelled are normalised. 1,160 samples of 58 PDFs (55 rifle cartridge / bullet tables, 3 handgun: 9 mm Luger, .40 S&W, .45 ACP; 67 powders); the
  pages list no more. Bullets of Federal (lengths from the project records, Syntech TSJ estimated).
- `winchester_extract.py manual.pdf` reads the Winchester Reloader's Manual (15th edition, 1997; `pdftotext -layout`; tables of rifle, handgun and shotshell data): rifle rows (bullet, powder, charge, velocity,
  pressure in C.U.P. or psi), the Fail Safe table (Winchester .270 / .308 / .300 Win. Mag. / .338 with Accurate, Hodgdon and Reloder powders, primer named), the handgun lists and the
  multi-powder matrices (two to three rows per bullet: the first load of a powder is the `start`, the last the `max` sample; the middle rows are dropped), the cowboy action loads and the shotshell
  tables (shot, primer, wad, hull). Cartridge lengths from the manual's maximum-length tables (C.I.P. L6 where it lacks the cartridge: .300 H&H, 6.5 x 55, .300 Weatherby, .357 Maximum),
  handgun barrels from its SAAMI barrel table, **rifle barrel assumed 24 in** (not named); Winchester bullets (lengths from the records), no twist. C.U.P. and LUP pressures are left out, psi are
  used (601 of the 782 bullet loads and 318 of the 362 shot loads have a psi pressure). 782 bullet loads (powders W231, W296, W540, W571, W748, W760, WMR,
  WSL, WSF, WAP, WST) and 362 shot loads (12 gauge 70 / 76 mm, 20, 16, 28 gauge, .410; WST, WSL, WSF, WAAP, 571, 296). Not read: 9 x 23 Winchester (4 loads) and .38 Auto (1), which are not in the
  records. Accuracy of the shipped powder records (`analysis/compare_physical_published.py`-style evaluation, 2026-10-23): rifle 5.4 % velocity rms (bias 0.0 %, 171 loads, W748 / W760 3.2 %),
  pistol 7.7 % (bias +0.1 %, 151 loads; W231 7.1 %, WST 8.4 %), pressure of the pistol loads 29.8 % rms (bias +17.5 %; 40 S&W +41 %, 45 Auto +15 %, 10 mm +17 %, 9 mm Luger -3 %). Only 322 of the 782
  loads are simulated: W540, WSL, WSF, WAP, W571 and WMR (420 loads) have no powder record, and about 60 loads of W231 / W296 / WST / W748 / W760 fail (very low velocities, magnum revolver charges).
  Shotgun: WST 94 loads 2.1 % velocity, 11.7 % pressure (bias -3.7 %).
- `speer_extract.py dir` reads the reloading data PDFs of Speer (speer.com > Reloading > Rifle Data / Handgun Data; the pages load an iframe at reloadingdata.speer.com whose
  `recipeJson` lists the PDFs, field `pdf_url`; 204 rifle and 8 handgun PDFs, downloaded into `sources/pdf/speer`): one PDF per cartridge and bullet (Hot-Cor, BTSP, TNT, Grand Slam,
  Gold Dot, ...), header with barrel (24 in; blank in a few PDFs, taken as 24 in), a table of the Speer bullets that share the data (the title's bullet is used, tested cartridge
  length of the table's first row), per powder the start and the maximum load with velocity, case and primer; no pressures, no twist. 4,757 samples of 212 PDFs (65 cartridges,
  Accurate, Alliant, Hodgdon, IMR, Ramshot, Vihtavuori and Winchester powders). The shipped powder records reproduce the rifle loads (4,285 simulated) with 5.2 % velocity rms
  (bias +1.2 %); only 41 handgun loads can be simulated (powders without records: BE-86, Sport Pistol, CFE Pistol, AutoComp) with 6.5 %.
- `handbook_csv_import.py` turns transcribed load tables (CSV, one row per ladder step or per start / maximum load) of the Hornady Handbook 10th edition, the Lyman Reloading
  Handbook 50th edition and the MidwayUSA LoadMap ladders (357 Magnum, 44 Remington Magnum, 45 ACP, 9 mm) into sample files (`hornady10_samples.csv`, `lyman50_samples.csv`,
  `lyman50_cast_samples.csv` with `gmaterial` = lead, `midway_samples.csv`) and drops what an existing sample file already has. The tables name no barrel: it is taken from the
  existing samples of the cartridge (`barrel_assumed` = 1). Lyman psi and the MidwayUSA psi become `pressure_bar` (C.U.P. is left out). 2026-12-03: 8,609 new Hornady, 6,104 Lyman
  (2,046 with psi), 4,432 Lyman cast (473) and 26,565 MidwayUSA samples (all with psi); HS-7 and SR 7625 got records from them.
- `by_maker.py` sorts all sample files by the maker of the powder and writes `sources/samples/by_maker/<maker>.csv` (Hodgdon, IMR, Winchester, Accurate, Ramshot, Alliant, ADI,
  Vectan, Vihtavuori, Lovex, Reload Swiss, RWS-Rottweil, Norma): the loads of every source for the maker's powders, identical loads once, a column `source` names the file.
  A source that lists powders of many makers (the H&N catalogue, a bullet maker's PDF such as Barnes) is split among the makers' files; run the script again after
  extracting a new source to `sources/samples/<name>_samples.csv`. 51,788 loads of 37 files.
- `samples_common.py`: matches cartridges (with the table's spelling variants) to `data/calibers` and bullets to `data/projectiles`,
  else an estimated length (`estimate_length.py`). A bullet is the record of the same maker, weight and diameter whose name shares the most words with the
  table's type; the tables' abbreviations (SMK, AB, BT, CC, BTSP, HOTCOR, GS, ...) are expanded per maker (`BULLET_WORDS`), and among records that share
  nothing (or equally much) the one closest to the estimated length wins. Until 2026-11-15 the first record of the weight was taken: Hornady 190 gr BTSP .308
  got the 42 mm CX (real about 33 mm; 7 loads "charge too high", +40 % pressure), Sierra 180 gr SMK the 28 mm RN Pro-Hunter. Since 2026-11-16 a record
  without a common word may only stand in when it has the same construction (copper, brass, lead, jacketed; `start_pressure.py`), else the length is
  estimated: a GMX took a lead-core record before. `Records.match` returns the record itself; `analysis/compare_physical_published.py --projectiles`
  uses it for the start values, so the comparison takes the same record as the length.
- `rematch_lengths.py sources/samples/*.csv [--write] [--estimates] [--stale]` looks up the lengths of existing sample files again with the current
  matcher (only rows whose length is one of the matcher's candidates; product-number matches, photo lengths and estimates stay; originals to
  `sources/samples_prematch`). Run 2026-11-15: 4,278 rows of 35 files changed. On these rows the shipped powder values gave pressure 11.9 -> 11.3 % rms
  rifle (3,090 loads), 18.0 -> 14.1 % pistol (bias +9.2 -> -0.4 %, 452 loads); velocity 3.79 -> 3.77 % rifle, 6.90 -> 7.22 % pistol (the powders were
  fitted with the old lengths). `--estimates` (2026-11-16, 814 rows): estimates that move into or out of a copper class after `estimate_length.py` learned
  XPB, Lehigh, Cutting Edge, MonoFlex, Naturalis (were lead-core estimates, about 20 % too short; estimated pistol copper loads -13.4 -> +3.6 % pressure).
  `--stale` (2026-11-16, 21,391 rows): the sample files keep the record length of their extraction day, and many records were measured or corrected
  later (Hornady 165 gr GMX 27.8 mm in the samples, a lead-core length; V-MAX 25 gr 15.7 -> 16.0 mm). On the changed rows (shipped values, before a
  refit): rifle velocity 3.43 -> 3.34 %, pressure 12.73 -> 12.53 % (18,379 loads); pistol velocity 7.75 -> 7.86 %, pressure 16.54 -> 16.08 % (2,200).
  Solid copper with validated lengths only (gValid, 7 Barnes TSX / TTSX, 53 rifle loads): +7.8 % pressure at 250 bar start pressure, +12.2 % with the
  records' 280-500 bar; the -5 % of copper loads in general came from wrong lengths, not from engraving (the model needs no copper material).
  The per-bullet start values of `analysis/fit_bullet_start_values.py` (gpressure / gfriction of 779 records, 2026-10-15) had been fitted against the
  stale lengths; with the corrected ones they made rifle loads worse (shipped powders: velocity 4.17 -> 4.25 %, pressure 12.73 -> 12.88 % against the
  construction classes). Reset 2026-11-16 to the classes of `scripts/data/bulletdata/start_pressure.py` (`--write --overwrite`), friction removed (185).
  `build_loads.py` now gives every load the start pressure the program uses (matching record, else the class); until then the fits ran every load at
  the solver's 250 bar. Ba refit on that (`refit.sh ... "build groups ba compare"`): shipped values rifle 4.17 % v / 12.67 % p, pistol 7.87 / 14.98 %;
  adopted W760, Accurate No. 9, Longshot, WSF, IMR 7828 SSC, Alliant 2000-MR, Reloder 17 (rifle 4.15 / 12.68 %, pistol 7.86 / 14.99 %; measured loads
  unchanged).
  Then the validated bullets got own values again (`fit_bullet_start_values.py --validated-only` on the corrected lengths, records with gValid only, rifle
  loads, at least 8 per bullet): on held-out powders velocity 3.30 -> 3.19 %, pressure 12.79 -> 11.53 % (4,368 loads) against the classes. 162 records written
  (79 with friction); all loads: rifle 4.15 % v / 12.24 % p (was 12.68 %), pistol unchanged. `build_loads.py` carries gfriction as well. A Ba refit on
  top adopted no powder.
  Copied loads (2026-11-16): `build_loads.py` keeps loads that are copies of each other once (`near_duplicates`: same powder, cartridge, bullet
  weight and kind, charge within 0.3 %, velocity within 0.1 %, pressure within 0.5 % when both have one; the velocity differences of same-charge pairs
  peak sharply below 0.05 % and spread evenly above). Removed 2,431 rifle and 206 pistol loads: Speer web -> Speer #14 609, Lovex 2019 -> 2020 553,
  Reload Swiss web / guide 418, Western -> Hodgdon 303, Speer #14 -> Alliant web 167, Winchester -> Lee 110, ... Shotshell loads are not checked:
  their tables give nominal velocities, and the near-equal pairs differ in wad or primer. Ba refit on the de-duplicated loads: shipped values rifle
  4.16 % v / 12.28 % p, pistol 7.90 / 14.98 %; adopted Lovex D073.4 (the most copied guide).
  Bearing surface from the bullet's mass (2026-11-17, `noseFromMass`, docs/SOLVER.md): sliding stress rifle 1.15 / handgun 0.4 MPa, caliber
  factors refitted (same 86 calibers), Ba refit adopted 16 powders (Alliant 2400, Sport Pistol, H4227, IMR 4007 SSC, IMR 4166, SR 4759, Lovex
  D032, Norma URP, RS52, RS62, Vectan Ba10, Tubal 3000/5000/7000/8000, N350); bullet start values kept (a refit was not better on held-out
  powders). Rifle 4.20 % v / 12.38 % p, pistol 7.75 / 15.05 % (before 4.15 / 12.28 and 7.93 / 14.96 %).
- `published_fit.py samples.csv --maker Lovex --base-from-name --source "..." --write` fits Ba per powder (form function 0 / 0.3 / 0.6)
  and writes the records of the powders with at least 40 samples and at most 6 % (Reload Swiss: 6.5 %) velocity error.
  Results: `lovex_fits.csv`, `rs_fits.csv`.

| Powder | Samples | Ba | Velocity rms | Pressure rms |
|---|---|---|---|---|
| Lovex S060 / S062 / S065 / S070 / S071 | 153 / 190 / 187 / 127 / 41 | 0.859 / 0.698 / 0.641 / 0.554 / 0.545 | 3.3 / 4.5 / 3.9 / 5.3 / 4.8 % | 11-17 % |
| Lovex S011 / D032 / S020 / D036 / D037.1 / D037.2 (handgun) | 78 / 79 / 80 / 69 / 46 / 16 | 4.18 / 3.22 / 3.22 / 2.00 / 1.45 / 1.07 | 8.1 / 6.7 / 8.3 / 9.1 / 8.4 / 11.5 % | 24-32 % |
| Lovex D073.4 / .5 / .6 | 62 / 61 / 139 | 0.659 / 0.646 / 0.601 | 3.8 / 3.8 / 3.6 % | 11.5-11.8 % |

The Lovex rows were refitted (2026-10-06) to the 2016 and the 2020 guide together (identical loads count once; the samples are the fitted ones, loads whose charge is too
high for the case are left out), with the physical values of the eight Lovex powders (`fit_physical_powders.py --only ... --merge`). D063 (7.4 % velocity error) keeps its record.
| Reload Swiss RS50 / 52 / 60 / 62 / 70 / 76 (web + guide 2025) | 327 / 466 / 619 / 442 / 404 / 146 | 0.534 / 0.561 / 0.507 / 0.455 / 0.441 / 0.373 | 5.0 / 5.8 / 5.4 / 5.9 / 4.8 / 5.3 % | 14-21 % |

The burn rates order as the manufacturers describe their powders (D073.4 faster than .5 faster than .6; S060 > S062 > S065 > S070).
Fitting a0, z1, z2 as well with the pressures does not help (pressure error 15 % -> 15 %, the parameters run to the limits), so the
form function stays the chosen one. Handgun powders are written as well, whatever their error (user's decision, 2026-10-08: the 2020 guide's
handgun tables are read by `lovex_extract.py`; their descriptions say "use with more caution"). Reload Swiss RS12-RS40 and RS80 (8-20 % velocity error) were added 2026-10-08 and refitted to the web page and the guide 2025 on 2026-10-10 (RS12 / 14 / 20 / 24 / 30 / 36 / 40 / 80: 242 / 149 / 212 / 143 / 125 / 117 / 292 / 126 samples, physical values refitted). Not included: Lovex S040, S053,
D060, D063 (fewer than 40 samples) and RS40 / RS80 (7 / 11 %).

## RWS (Rottweil powders)

`rws_extract.py` reads the table of rws-ammunition.com/de/infotainment/wiederladen (one HTML table, 451 rows: cartridge, bullet, Rottweil powder, maximum
and minimum charge, primer, case, cartridge length, velocity v3 of the maximum load 3 m from the muzzle; saved as `sources/pdf/rws_wiederladen_page.html`).
448 samples (maximum loads only; 10.3 x 60 R is not in the records). No pressures are published. The test barrels come from chapter 9 of the RWS
reloading book (`rws-ammunition.com/fileadmin/.../Wiederladebuch/Kapitel_9_Wiederladebuch.pdf`, page 20): 600 mm for most cartridges, 650 mm for the
magnums and a few others (`BARRELS` in the script). Only velocities are fitted.
`published_fit.py --maker RWS-Rottweil --no-pressure --max-rms 6 --min-samples 10` writes R901 / R902 / R903 / R904 / R905 / R907 (Ba 0.71 / 0.79 / 0.55 / 0.61 / 0.45 / 0.68,
velocity error 3.0-4.4 %; `rws_fits.csv`). The single/double base type is not published (the better fit decides), so the Ba values do not order strictly by the
powder numbers. R906 (1 load) is not written.

## Hodgdon, IMR, Winchester, Accurate, Ramshot

- `hodgdon_extract.py manual.pdf` reads the rifle tables of the Hodgdon Reloading Manual 2024 (two columns per page; the right column starts
  at the page's second "Powder" heading): per cartridge barrel, twist, per bullet maker code, weight, type, cartridge length, per powder start
  and maximum load with velocity and pressure. Pressures in CUP are not comparable to PSI: those rows keep only their velocities.
  The primer of the test cartridge is the column `primer` (the table's text, e.g. "WIN LR Magnum"; `scripts/data/primers.py` gives the
  type), used by `analysis/fit_primers.py`.
  14,000 samples of about 100 powders.
- `hodgdon_rldc_extract.py export.pdf...` reads PDF exports of Hodgdon's Reloading Data Center (the search result of one cartridge, "Print" ->
  PDF; saved in `sources/pdf/hodgdon_rldc/`): one comma-separated row per load with bullet (weight, maker code, type), case, primer, powder maker
  and powder, cartridge length, start and maximum load (grains, ft/s, PSI or CUP); twist and barrel from the header. CUP rows keep only their velocities.
  308 Winchester (2026-11-15): 586 loads, 1,130 samples, 702 of them also in the manual (velocities within 4.6 %), new are e.g. IMR 4166, IMR 4320, H414.
  Shipped values on it (physical model): velocity 2.3 % rms (bias -0.7 %, 1,093 rifle loads), pressure 13.6 % (+4.2 %, 955 loads); the 37 subsonic
  loads (Trail Boss, Titegroup, A5744, No. 2) 9.4 %. Pressure by lab: the Accurate / Ramshot rows (Winchester LR primer) have no bias, the Hodgdon / IMR /
  Winchester rows (Federal 210M) +10 to +20 % (CFE 223, BL-C(2), IMR 4166 / 4320, StaBALL) with velocities within 1-2 %.
  Not a powder problem: on all cartridges of the Hodgdon manual the same 16 powders are at -1.6 % pressure bias (Lee, Lyman +2.5 %), but 308 Win. runs high
  in most sources (Hodgdon +2.8 %, Lee +5.1 %, ADI +11.3 %, Lyman +12.8 %; 30-06 and 6.5 Creedmoor about 0): a cartridge effect, which only a rifle caliber
  factor could take (open). A Ba refit cannot: IMR 4166 fitted on its pressures goes 21.7 -> 10.4 % pressure but 2.9 -> 4.5 % velocity.
  Ba refit with these loads and the rematched lengths (`analysis/refit.sh ... "build groups ba compare"`, 2026-11-15): totals unchanged (rifle 4.26 % v,
  12.36 -> 12.14 % p; pistol 7.92 -> 7.93 %, 15.87 -> 15.89 %), adopted Accurate LT-32 (Ba 0.507 -> 0.514) and Vihtavuori 3N37 (3.65 -> 3.89).
- `west_extract.py guide.pdf` reads the Western Powders Handloading Guide 8.0 (Accurate and Ramshot powders). Its text layer has a space
  between all characters of a data row, so a row is read with all spaces removed. 5,500 samples.
- `published_fit.py a.csv b.csv --source "..." --fits fits.csv --write` merges the files (identical samples count once), fits Ba per
  powder as above and writes the records with at most 6 % velocity error from at least 40 samples (`hodgdon_western_fits.csv` has all).
  The rifle powders fit with 3-5.5 % velocity and 11-25 % pressure error, the pistol and shotgun powders (Titegroup, Universal, Clays, W231,
  Unique, ...) with 7-20 %: the model is made for rifle pressures; they are written as well (decision 2026-10-08), with a low `Qlty` and the
  "use with more caution" note.
- The burn rates order as Hodgdon's own burn rate chart (H4198 > H322 > H335 > H4895 > Varget > H4350 > H4831 > H1000 > Retumbo, ...).
- Scaled start pressures (2026-12-16, `scaled_start_pressures`): Hodgdon's tables (web and RLDC) give the start loads of Accurate and
  Ramshot powders the maximum load's pressure scaled with the charge (start->max exponent 1.00 in 1,450 of 1,600 rifle and 690 of 700
  pistol pairs; measured tables 2.2-2.5 for the same powders). Without them, the same powder rises alike in every publisher's tables
  (publisher explains 0.3 % of the exponent's variance, the powder 8 %). Cleared 1,477 rifle and 679 pistol start pressures. Ba-only
  refit: pressure better, velocity worse (no powder adopted); form refit (`--fit form`): adopted Accurate 2015, 2200, 2460, 3100, 4350,
  8700, LT-32, Ramshot Big Game (their max loads +3.6 -> -1.5 % in Hodgdon's data, velocity -1.7 -> -0.3 %); rejected Accurate No. 5
  and No. 7 (Midway ladders fit, Hodgdon's max loads -2 -> -10 % and +0.6 -> -13 %). Rifle 4.72 / 12.04 -> 4.69 / 11.98 %, pistol
  8.33 / 15.18 % unchanged; measured loads unchanged.

Not used: Norma (norma-ammunition.com, one page per cartridge with minimum and maximum charge and velocity): no test barrel and no
pressures are published, and with an assumed barrel the fitted Ba values did not follow the manufacturer's burn rate chart. Norma's
burning rate chart (relative velocity and pressure of one reference load, many manufacturers) is a ranking, not a load: Ba estimated from
it has about 10 % scatter (against the Vihtavuori records), too coarse for records. Hodgdon's, Alliant's and Accurate's websites refuse
automated requests or are not available. Vectan's website lists only black powder charges.

## Vectan (Nobel Sport catalogue)

`vectan_extract.py catalogue.pdf -o vectan_samples.csv --ocr-cache ocr.json` reads the pistol, revolver and rifle tables of the Vectan
reloading catalogue (pages 6-23). They are drawn as graphics without a text layer, so the pages are read with RapidOCR
(`pip install rapidocr-onnxruntime pillow numpy`); the columns are found from the positions of the words, the cartridge names are
matched to the records by a table of the OCR spellings, and rows with implausible values (start load above the maximum, ...) are
dropped (`--list-dropped`). 1,146 samples of 11 powders. The catalogue gives **no test barrel and no pressures**: the barrel is
assumed (600 mm rifle, 120 mm handgun) and only velocities are fitted.

- Rifle powders Tubal 3000 / 5000 / 7000 / 8000 (`published_fit.py --base single-base --max-rms 6.6`): Ba 0.776 / 0.701 / 0.601 / 0.514
  (as the catalogue orders them, 3000 the fastest), velocity error 6.5 / 6.0 / 4.9 / 4.4 %. A rifle barrel 100 mm shorter changes Ba by about
  10 %. Physical model: Ba 1.44 / 1.27 / 1.10 / 0.93 with the median form function, velocity 5.5 / 3.7 / 2.7 / 2.9 %.
- Handgun powders (Ba6 1/2 ... Ba10, A1, AS): velocity error 10-16 % and Ba that depends strongly on the assumed barrel (Ba9: 2.2 with
  200 mm, 3.3 with 80 mm): included since 2026-10-08 (A1, AS, Ba6 1/2, Ba7 1/2, Ba9, Ba9 1/2, Ba10; the barrel of 120 mm is assumed).
- Not read: the shotshell tables (pages 27-44, with pressures; A24, AS, A1, A0, 206 SV, 206 V, D20, Prima SV, Prima V, GM3).

## ADI Powders (Australia)

`adi_extract.py -o adi_samples.csv --cache dir` reads the rifle data of adiworldclass.com.au/data-rifle: one page per cartridge (191), with
the test barrel (barrel length, twist, primer) and per bullet and powder the cartridge length and the starting and maximum load with
velocity and pressure (psi). The site shows the data only after the visitor acknowledged its warnings; running the script submits that form
once (the user of the script accepts the Warnings and Reloading Safety pages of ADI). Subsonic and reduced-recoil loads are skipped. 7,296
samples (3,251 with pressure) of 21 powders on 133 cartridges (the others are not in the C.I.P. records).

Fitted with `published_fit.py --min-samples 20 --max-rms 6.5 --min-cartridges 3`: 13 powders (AR2205, AR2206H, AR2207, AR2208, AR2209,
AR2213SC, AR2217, AR2218, AR2219, AR2225, Bench Mark 1, 2, 8208), velocity error 4.2-6.4 %, pressure error 13-27 %. Physical model
(`fit_physical_powders.py`, form function fitted from the pressures): velocity 4.6 %, pressure 11 % rms over all 13. The pistol and
shotgun powders (AP100, AP50N, AP70N, APS350-APS950, AS30N, Trail Boss, AR2206: 8-16 % velocity error) were added 2026-10-08.

`adi_extract.py --weapon pistol` reads the pistol and revolver data of the same site (`/data-pistol/`, 83 cartridges, 2,340 samples of 52 cartridges, 918 with pressure).
On these loads the powders fitted on rifle data (physical model) come out 0.8 % low in velocity (7.6 % rms) and 13 % low in pressure (18 % rms).

## Sources saved locally (`scripts/data/loaddata/sources/`, not in the repository)

The manufacturers' manuals and pages are kept for later refits in `scripts/data/loaddata/sources/` (git-ignored: the files are the
manufacturers' publications, not ours to redistribute). `pdf/` holds the documents, `samples/` the CSV files made from them with the
extractors above (re-made 2026-10-04, ready for `fit_physical_powders.py`, `calibrate_published.py` and `analysis/scan_physical.py`),
`adi_*_pages/` and `vv_cache/` the downloaded web pages and the Vihtavuori database.

| Source | File | Where it came from |
|---|---|---|
| Hodgdon Reloading Manual 2024 | `pdf/Hodgdon_Reloading_Manual_2024.pdf` | hodgdonpowderco.com/wp-content/uploads/2025/10/Hodgdon_Reloading_Manual_2024.pdf |
| Western Powders Handloading Guide 8.0 | `pdf/WesternPowdersHandloadingGuide8.0_WEB-1.pdf` | provided by the user |
| Lovex rifle data (Explosia, reloading_Lovex_EN_37) | `pdf/Lovex_reloading_EN_37_rifle.pdf` | www.reloading.co.uk/trade/lovex.pdf (explosia.cz refuses automated requests) |
| Lovex rifle data 2020 (Explosia, Czech edition; `lovex_extract.py` translates its headings) | `pdf/Lovex_EXPLOSIA_reloading2020_cz.pdf` | provided by the user (explosia.cz); 1,102 samples, 79 loads more than the 2016 guide (D063 +6, S071 +4, S040 / S053 unchanged) |
| Reload Swiss loading data | `pdf/rs_loading_data_page.html` | www.reload-swiss.com/en/loading-data/rs-loading-data |
| Vihtavuori reloading database | `vv_cache/vv_data.json` | vihtavuori.com/reloading-data/reloading-data-tool/ |
| ADI Powders rifle and pistol data | `adi_rifle_pages/`, `adi_pistol_pages/` | adiworldclass.com.au/data-rifle/, /data-pistol/ |
| Vectan catalogue (Nobel Sport) | `pdf/Vectan-Reloading-catalogue_vUS_compressed.pdf` | shootersworldpowder.com/wp-content/uploads/2025/05/Vectan-Reloading-catalogue_vUS_compressed.pdf (user) |
| Hodgdon Reloading Data Center, 12 gauge 2 3/4" | `pdf/Hodgdon_RLDC_12ga_2.75_export.pdf` | export of the Reloading Data Center (user) |

Sample counts (2026-10-04): Hodgdon 14,664 (122 powders, 10,563 with pressure), Western 5,526 (29, 2,770), Lovex 1,056 (11, 528),
Reload Swiss 2,002 (14, 2,002), Vihtavuori 16 powders (no pressures), ADI 9,636 (rifle 7,296 + pistol 2,340).

## Shotshells (re-made 2026-10-05)

`hodgdon_shot_extract.py` (Hodgdon manual, 2,616 loads), `alliant_shot_extract.py` (Alliant Reloader's Guide 2022, 1,993 loads, downloaded from
alliantpowder.com/resources/catalog/AP398_2022AlliantPowderReloadersGuide_NoCrops.pdf) and `vectan_shot_extract.py` (Vectan catalogue, 450 loads, 12 /
16 / 20 gauge, nine powders) give the shot samples (`sources/samples/*_shot_samples.csv`). `analysis/calibrate_shotshell.py` fits the shot constants and
the burn rate of every shotgun powder to them. The refit with the shot constants free gave no better result (velocity 3.1 % instead of 2.9 %,
pressure 15.0 % instead of 15.6 %), so the constants stayed and only the burn rates were refitted (Hodgdon's pressure bias -7.9 % -> -3.0 %).
`analysis/fit_shot_factors.py` fits the factors of the shell (hull), wad and primer named in the tables (`shell`, `wad`, `primer` columns; the shell is the
table heading) in 4 seconds: the sensitivities of every load to the two shot factors are measured once, the factors then follow from a ridge-regularised linear
least squares and are checked with true simulations on held-out series (the load names its parts in the caliber entries `shothull`, `shotwad`, `shotprimer`).
The remaining error is that of the tables: the pressure depends on the wad (-27 % DRV-12 ... +11 % CB 6118 against the model's average) and the primer;
with a correction per wad and primer it would still be 12 %. A capacity factor per gauge would remove the 20 gauge bias (-12 %) but the 16 gauge (+13 %)
and 3.5" (-15 %) loads, which are few, point the other way: no term was added.

## Speed

The fit runs thousands of simulations. The solver uses a secant method (Illinois) instead of 70 bisections per step
(2.6 ms instead of 17.5 ms per simulation, identical results) and `powderfit::fit` runs the samples on all cores
(`Options::threads`).

## Recalibrating the solver on published pressures (experiment, not adopted)

`tools/csr_eval` simulates a samples CSV with the project's propellant records and any solver constants (`--set name=value`, `--ba "Maker Name=value"`);
`analysis/calibrate_published.py` uses it to fit shared solver constants and the burn rates of a few powders jointly (6 powders with the most samples:
Accurate 4350, Ramshot Hunter, Accurate 2700, Ramshot Magnum, Ramshot Big Game, Hodgdon H4350; 2169 loads, 3/4 of the cartridges) and compares
them with the current constants (burn rates refitted): on the held-out cartridges (788 loads) and on other powders (IMR 4350, Varget, H4831,
W760, IMR 4064, Accurate 2520, IMR 4831, H4895; Ba fitted on the training cartridges, 833 held-out loads). `grt_compare` shows the effect on the
accuracy against the original program (349 runs; current: mean |pmax| 2.81 %, |vmuz| 0.83 %).

| Constants | Pressure error, trained powders / held-out cartridges / other powders | Velocity error (same) | grt_compare mean pmax / vmuz |
|---|---|---|---|
| current | 17.5 / 18.2 / 15.3 % | 4.0 / 4.7 / 5.0 % | 2.8 / 0.8 % |
| 10 constants free | 7.2 / 8.9 / 8.7 % | 3.4 / 3.4 / 3.1 % | 40 / 5.5 % |
| 10 constants within +-30 % | 12.5 / 14.0 / 11.2 % | 3.5 / 4.1 / 3.9 % | 29 / 9.7 % |
| impetus, capacity, burn exponent only | 14.2 / 16.1 / 12.9 % | 4.1 / 4.9 / 4.9 % | 46 / 16 % |

The published pressures are fitted much better (and it generalises to other cartridges and powders), but with constants that are unphysical
(negative density factors, kinetic factor 1.9, capacity factor 0.26) and that no longer reproduce the original program. The original's model
differs from measured pressures by about 17 % rms on these loads; the solver follows the original, not the measurements.

### The "Published load data" profile (Settings > Solver)

A second fit keeps the records' burn rates (as a user's load would use them, no refit per powder) and fits `burnRateScale` and eleven constants
within limits (22 powders: Accurate 2230 / 2460 / 2520 / 2700 / 4064 / 4350 / Magpro, Ramshot Big Game / Hunter / Magnum / TAC, Hodgdon H1000 / H4350 /
H4831 / H4895 / Hybrid 100V / Varget, IMR 3031 / 4350 / 4895 / 7828, W760; 5449 loads). Tested on the held-out cartridges and on 9 other powders
(Accurate 2015, LT-30, Hodgdon H335, Retumbo, IMR 4064, 4831, 8208 XBR, StaBALL Match, Ramshot X-Terminator) with the records' burn rates:

| Constants | Pressure error (trained powders, held-out cartridges, other powders) | Velocity error (same) | grt_compare mean pmax / vmuz |
|---|---|---|---|
| original | 17.2 / 15.9 / 15.9 % | 4.0 / 4.5 / 4.6 % | 2.8 / 0.8 % |
| published (in the program) | 9.4 / 10.1 / 10.2 % | 3.4 / 3.5 / 3.4 % | 27 / 4.8 % |

Several constants sit at their limits (kinetic factor 1.5, intrusion 0.3, initial gas 1.2) and the covolume and solid-volume terms go to zero: the
profile is empirical. `calibrationFor(CalibrationProfile::Published)` in `src/core/ballistics/solver.cpp` holds the values.

### Powders with less data

`published_fit.py --skip-existing --min-samples 9 --min-cartridges 3 --max-rms 7` looks at the powders that have no record yet. Written: Lovex S040 (9 loads),
S053 (14), D063 (20; 7.1 %), Accurate 4100, Ramshot Enforcer, Hodgdon H110 and Winchester W296 (125-190 loads, but 6.2-6.9 % velocity error and 25 %
pressure error; H110 / W296 are magnum handgun powders). Their descriptions say "use with more caution". Written 2026-10-08 (the rule is: pistol powders are always included): the pistol and shotgun powders
(Accurate Nitro 100, No. 2 / 5 / 7 / 9, Hodgdon Titegroup, Universal, Clays, Longshot, HS-6, W231, W244, Trail Boss, ... 8-19 %), Reload Swiss RS12-RS40 and
RS80 (7-22 %), Hodgdon LVR (11 loads, 2 cartridges), CFE BLK (10.6 %), H4227 / IMR 4227 (8.7 / 8.9 %). `more_*_fits.csv` have the numbers.

### Shotgun loads

`hodgdon_shot_extract.py manual.pdf` reads the shotshell tables of the Hodgdon Reloading Manual 2024 (pages 173-194: 12 gauge 2 3/4", 1 and 1 1/8 oz lead
shot, Federal, Remington, Winchester, Cheddite and Fiocchi hulls, many wads and primers; charge, velocity, pressure in PSI): 3,448 loads of 10 powders
(Clays, Titewad, International, 700-X, Universal, Longshot, Titegroup, Super Handicap, WST, Competition). `csr_eval` simulates rows with a `shot_g`
column in shotshell mode (the CIP dimensions of the hull by gauge and length, shot column + 25 mm wad and 2.5 g wad as the projectile, 28" barrel).
`analysis/calibrate_shotshell.py` fits the burn rate of each powder (and, in a second step, the three shotshell constants), holding out the loads with the
Winchester 209 primer:

| Constants | Training: velocity / pressure | Held-out primer: velocity / pressure |
|---|---|---|
| current shotshell constants, Ba fitted | 3.2 / 14.6 % | 3.1 / 15.2 % |
| constants fitted too (capacity 1.94, friction 0.012) | 3.0 / 14.5 % | 3.0 / 15.1 % |

The constants hardly move, so they stay (the earlier fit to 64 loads was good); what was missing were records of the shotgun powders (rifle and handgun records
gave 30 % and more). The remaining pressure error is the scatter of the data: the same charge gives different pressure with another wad or primer. The records
(lot "shotshell") are only valid in shotshell mode.

`alliant_shot_extract.py guide.pdf` reads the shotshell tables of Alliant's Reloader's Guide 2022 (lead shot only; layouts: shot in ounces with one cell
"19.0 grs 7800 psi" per velocity level, and the international loads in grams with a (grains, psi) pair per powder; the cell belongs to the velocity column whose
heading starts nearest to it - in 866 pairs of neighbouring velocity levels the charge falls in 33, so the assignment is right): 1,993 loads of 14 powders (12, 16,
20 and 28 gauge, .410). Together with Hodgdon's, 5,198 loads give (current shotshell constants, Ba fitted):

| Loads | n | Velocity (bias) | Pressure (bias) |
|---|---|---|---|
| 12 gauge 2 3/4" | 5,039 | 3.1 % (-1.1) | 13.8 % (-0.6) |
| 12 gauge 3" | 36 | 3.0 % (-0.5) | 14.6 % (+2.2) |
| 12 gauge 3 1/2" | 31 | 5.3 % (-4.8) | 16.6 % (-13.4) |
| 20 gauge | 79 | 2.1 % (-0.3) | 18.7 % (-16.0) |
| 16 gauge | 13 | 5.1 % (+4.8) | 27.9 % (+25.7) |

Records for Alliant Red Dot, Green Dot, Blue Dot, Unique, Herco, Promo, American Select, Clay Dot, Pro Reach and 20/28. Not written: e3 (its burn rate runs to the
limit of the fit), 410, 2400 and Power Pro 300-MP (1-16 loads, and the .410 and the 2 3/4" 20 gauge hull data do not constrain them). The model's powder space and
friction constants are the same for every gauge; the gauge-dependent pressure bias of the 20 and 16 gauge loads suggests they would need their own factor, but 13-79
loads are too few to fit one.

`vv_shot_extract.py` reads Vihtavuori's two shotgun tables (12/76, lead and steel shot, 2020; 48 start and maximum loads of N320, N340, 3N37, 3N38 and N105; 28" barrel,
velocity 2.5 m in front of the muzzle, 3 mm pellets, no pressures). `analysis/fit_vv_shot.py` fits their shotshell burn rates (records of lot "shotshell"): the rifle / pistol
records gave -10.6 % bias, 13.5 % rms in shotshell mode, the fitted ones 3.0 % rms; fitted on the lead loads and tested on the steel loads (and the other way round)
4.4 % and 2.2 %. Velocities alone do not fix Ba (N320 ran to 20 and 1,200 bar), so the fit has a one-sided penalty above the C.I.P. maximum of 1,050 bar; the maximum
loads come out at 440-1,130 bar. The 2020 tables lower four maximum loads of an older edition (40 g 3N37 and N105, 44 g 3N37 and N105) and no longer have the 48 g load.
`csr_eval` takes the lot "shotshell" records for shotshell rows only and the others for all other rows, and the optional column `shot_density` (steel 7.87 g/cm3).

## Alliant Powder online guide (2026-10-14)

`alliant_web_extract.py` reads the recipe pages of Alliant's Reloader's Guide on alliantpowder.com (pistol / revolver `gtypeid=1`, 211 recipes; rifle `gtypeid=2`,
605 recipes; the pages need the site's safety notice accepted first, i.e. the session cookie of its "Enter the Guide" link; saved to `sources/alliant_web/`).
Per recipe: cartridge, bullet, minimum overall length, test barrel, primer, powder, charge and velocity of the maximum load (Alliant: reduce every charge by
10 % for a start load). The pressure column is commented out of the pages: it is not read. 1,522 samples of 30 powders; 26 have at least 9 samples from 3
cartridges and get records (`published_fit.py --maker Alliant --no-pressure --min-samples 9 --min-cartridges 3`) and physical values (`fit_physical_powders.py
--fit ba`, form function = median of the others): velocity error rifle powders 1.7 - 4.4 %, pistol powders 2.7 - 10.2 % (Bullseye 10.2 %, 2400 8.6 %).

## Quality of a fit

Every record written by `vv_to_json.py`, `published_fit.py` and `csr_fitpowder --out` gets the propellant column `Qlty` (the original's
"Model quality", 0..1 in steps of 0.05, 0 = unknown): `(1 - velocity rms / 15 %)`, with pressures averaged with `(1 - pressure rms / 30 %)`,
times `min(1, loads / 100)`. `scripts/data/fit_quality.py` and `powderfit::fitQuality` (`src/core/ballistics/powderfit.cpp`) are the two implementations.
The existing records were graded from the numbers in their descriptions (N150: 0.55-0.7, the Lovex powders with 20 loads and 7 % error: 0.05-0.2).

### Handgun start pressure (2026-10-08)

The Lovex handgun tables (2020 guide) showed that the physical model under-predicts the pressure of high-pressure pistol cartridges and over-predicts
that of low-pressure ones whatever the burn rate: the start pressure that removes the pressure bias is about 580-620 bar for the 9 mm Luger, 9x21, .40 S&W, 10 mm,
.357 Magnum / SIG and .44 Magnum and 80-330 bar for the cartridges below 1,600 bar. One burn rate per powder cannot do this (Qex, k and the form function
trade off against Ba; the pressure error stays at 31 %). `Calibration::handgunStartFraction` (0.3, physical profile) sets the start pressure of C.I.P. table IV
cartridges to at least 0.3 x the permitted pressure when the barrel is shorter than `handgunMaxBarrel_mm` (400 mm; in rifle barrels the higher value made the
pressure worse: 44 Rem. Mag. and .357 Magnum from rifle barrels). Physical burn values of the 69 powders with handgun loads refitted. Over all sample rows (rms,
mean error):

| Group | Loads | Before | After |
|---|---|---|---|
| Handgun cartridges, barrel < 400 mm | 5,966 | v 12.2 (-3.8) %, p 30.4 (-17.1) % | v 11.0 (-0.8) %, p 23.6 (+6.5) % |
| Handgun cartridges, rifle barrel | 167 | v 6.1 %, p 37.6 % | v 6.6 %, p 37.2 % |
| Rifle cartridges | 33,878 | v 3.9 %, p 14.0 % | v 3.9 %, p 13.9 % |

Open: heavy, large-bore bullets (.45 Auto / Colt / GAP, 10 mm, 38 Special) still come out 9-25 % too fast; .44 Rem. Mag. (-40 % velocity) and 9 mm Makarov
(-20 %) look like record problems.

*2026-10-30, no barrel limit (issue 11):* the 400 mm limit made the peak pressure of a .357 Magnum jump by half between a 15" and a 16" barrel. On the
loads of 2026-10-29 (build_loads.py, 11,567 pistol loads) the carbine loads need the higher start pressure too: .357 Magnum at 406-508 mm -13..-9 % -> -3 %
velocity, .44 Rem. Mag. at 457-508 mm -9..-5 % -> -1 %, its 508 mm pressures -22 % -> +9 %; only the .221 Rem. Fireball from 610 mm rifles gets faster
(+0.2 -> +6.7 %, while its 273 and 356 mm loads need the rule). The limit is gone: pistol 7.94 -> 7.83 % velocity, 16.08 -> 15.95 % pressure rms. A linear taper
between 460 and 700 mm scored the same (7.81 / 15.92 %) but lets the velocity fall with a longer barrel, so it was not adopted.

## Refit with the new sources (2026-10-23)

Barnes (3,904 loads) and H&N (139) were added to the samples (`by_maker.py`, files per powder maker). Refit of the physical burn values of all powders with the
current solver, judged on all published loads of the cleaned samples (`filter_published_outliers.py`; 81 new loads dropped), rifle / pistol, with the bullet
start pressures of the records:

| Values | Rifle v / p rms | Pistol v / p rms |
|---|---|---|
| shipped | 3.64 % / 11.76 % | 7.20 % / 16.66 % |
| Ba refitted, forms kept (167 of 197 powders, mean -1.9 %) | 3.60 % / 11.40 % | 7.28 % / 16.63 % |
| shipped + 4 powders from the multi-start form search (adopted) | 3.63 % / 11.76 % | 7.20 % / 16.66 % |

A free refit of Ba, a0, z1, z2 of the powders with pressures is clearly worse (rifle velocity 10 %). The Ba refit is neutral (rifle +-0.05, pistol +0.08 points): not adopted.
`analysis/fit_physical_multistart.py` (8 starts: current, 6 k-medoid form shapes of the pressure-fitted powders, H4198) found a start with at least 1 % lower cost for 13 of
the 52 powders without pressures; adopted where the velocity error of their own loads fell by 0.1 point or more: Alliant 4000-MR (3.17 -> 1.90 %), Reloder 26 (4.70 -> 3.28 %),
TS 15.5 (3.18 -> 2.60 %), IMR 7977 (7.03 -> 3.77 %). Not adopted: N120 (the 458 SOCOM pressure goes from 1703 to 2384 bar, measured 1840) and N340 (DEVA 9 mm 1826 -> 1928 bar, measured ~1800)
and the others, which fit their cost better but not their velocities.
Pitfall: `csr_eval --physical X.json` needs `calibers.json` next to X.json (see above); without it every comparison is biased (rifle +0.3, pistol +0.9 points).

Reproduce: `analysis/refit.sh build/release/csr_eval <scratch dir>` (Release csr_eval, venv with numpy + scipy via `PYTHON=`; `build` combines every file of `sources/samples` into one load file per class (`build_loads.py`: loads kept once, invalid ones dropped by range / energy / pressure / duplicate checks and by the simulated pressure, `removed.csv` lists them), `groups` splits the powders, `ba` refits Ba of both groups, `multistart` is the slow form search, `compare` judges every candidate against the shipped values, per powder (`adopt_report.py`) and on the measured loads; the data tree is not changed). The powders with pressures are those with at least 10 measured pressures, the others (at least 20 loads) get the C.I.P. limit minus 50 bar for their maximum loads. Adoption is by hand with the rule above.
