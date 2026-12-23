# Release notes

Changes in ChamberSim Reloaded. Pre-built binaries are on the
[releases page](https://github.com/Schildkroet/ChamberSim-Reloaded/releases).

## 0.21

### Added and changed

- **Powder search** (*Tools > Powder search…*). Simulates the current load with every powder of the database and lists the largest charge
  of each that stays within your maximum pressure and load ratio, or that gives the muzzle velocity you want. The powder you pick goes
  into the load with its charge.
- **More chronograph files.** *Import chronograph file…* also reads Athlon Rangecraft (`.xlsx`), Caldwell, ProChrono and FX Connect
  (CSV) files, and velocity and peak pressure from PressureTrace II (`.ptc`) and GRTrace (`.grtrace`) files. A GRTrace file also
  brings its powder charges.
- **Open loads by drag and drop.** Drop one or several `*.csrload` or `*.grtload` files anywhere on the window.
- **One program window.** Opening a load file while the program is running (double click, second start) shows it in the running
  program instead of starting another one. `--new-instance`, or any other command line option, still starts a second one.
- **Caliber 8.6 Blackout (8.6 BLK).** Case and chamber dimensions, rifling and the maximum pressure (62,000 psi =
  4275 bar) from SAAMI's drawing of 2026; the case capacity (47.8 grain H₂O) is estimated from the outline like for the
  other calibers, so measure your own brass for best results.
- **Caliber 6 mm GT.** Case and chamber dimensions from SAAMI's drawing of 2022.
- **Compressed loads are marked.** A load ratio above 100 % shows *(C!)*, in the results and in the ladder table.
- **Charts.** The position axis now shows the bullet travel from its start position (0 at the left edge) instead of the position
  of the bullet base. The permitted-pressure bands are named in the legend, and in a narrow window the burn-rate chart moves below
  the results instead of being cut off.
- **`csr_sim` and GRT files.** `*.grtload` files are calculated with GRT Original by default, like in the program (before: the
  Physical Model unless `--grt-original` was given). Each row also names the model and the permitted pressure and flags a load
  above it.

- **Physical Model: start loads of rifle cartridges.** Within a load table the model's pressure rose too little from the start to
  the maximum load, so start loads came out too high (+1.5 % against the maximum load, Reload Swiss +8 %) and the velocity gained too
  little with charge (0.79 of the published rise ~ charge^0.91). The burn rate now depends a little more on pressure, and the powders'
  burn rates were refitted: start loads +0.4 % (Reload Swiss +6.6 %), velocity rise 0.84, which also makes ladders closer to the published
  tables. Overall rifle accuracy is about the same (velocity 4.7 %, pressure 12.2 % rms on all published loads); pistol and revolver
  loads are unchanged.

- **Physical Model: a small pistol primer no longer changes the result.** Changing from a standard to a magnum small pistol primer
  lowered the simulated pressure by 8-12 % in cartridges such as the .327 Federal Magnum, .22 Hornet and .32-20. The published loads show no
  such effect: the difference came from the cartridges and powders of the fit. The start pressure now stays that of the cartridge's usual
  primer. Loads with the usual primer give the same results as before.

- **Copper bullets start at 300 bar.** Monolithic copper bullets (Barnes TSX/TTSX/LRX, Hornady CX/GMX, ...) now start at 300 bar
  instead of 350, which brings their pressure 3 % down to about right; CNC-turned lead-free bullets with driving bands (Fox, Hasler,
  Sax, Styria Arms AERO, GPA) keep 250 bar. Loads with these bullets give somewhat lower pressures than before.

- **Physical Model: Accurate and Ramshot rifle powders.** Hodgdon's tables give start-load pressures for these powders that are
  only the maximum load's pressure scaled with the charge, not measurements; the fits no longer use them. Refitted on the rest:
  Accurate 2015, 2200, 2460, 3100, 4350, 8700, LT-32 and Ramshot Big Game. Their maximum loads came out 2-5 % high in pressure and
  now within 2 %, velocity is closer (e.g. Accurate 3100 5.3 -> 4.0 % rms). Loads with these powders give somewhat lower pressures
  than before.

### Fixed

- **Changing the powder of a GRT file.** After *Use the database values…*, a different powder selected afterwards was replaced by the
  file's old one when the load was saved as `*.grtload`.
- **GRT files keep their gas leakage and custom ladder steps.** Both were lost without a word when such a load was saved. They now stay
  in the file, in `*.csrload` and in the `*.grtload` export. The program still does not simulate them; a banner in the load (and
  a warning of `csr_sim`) says so. Changing the charge step replaces the custom steps.
- **Fitting a powder.** Applying a fit dropped the grain geometry of the Physical Model, and a fit that improved only the GRT values
  switched the powder's physical burn values off. A fit of z1 or z2 alone could also put z1 above z2.
- **Ladder steps say why they failed.** Every failed step was called "charge too high"; it now also names a stuck bullet or invalid
  input. The table of the Charge tab follows the chosen charge unit.
- **Existing files are not replaced without asking** when the program adds the file name suffix (load, record, PDF).
- **Settings: Cancel, Esc and the close button undo everything** that Apply has changed, including the solver profile and the database.
- **Measurements keep their exact values.** Leaving the temperature, air pressure or humidity field rounded the stored value and marked
  the load as changed.
- **Smaller corrections:** the burn-rate chart shows the z1 and z2 in use; the throat angle is no longer shown as a length; the report
  shows "–" instead of a red mark when the powder burns out after the muzzle; a load given by a relative path opens only once.
- **Bullets seated less deep than their boat tail** (or hollow base) now take only the part inside the case off the case volume,
  so such loads give slightly different pressures and velocities.
- **"Invalid input" names the box** that is wrong.
- **Calibers without a groove diameter:** the bullet lists of the new-load dialog and of the load filter by the bullet diameter.
- **Measurements:** a charge name made from the charge follows it when the charge is changed.
- **Database:** a missing C.I.P. date stays empty instead of becoming today's date, and exporting one of your own bullets no longer
  warns that "gValid must be true or false".
- **Translations:** the messages of the chronograph file import and the close button of the dialogs were shown in English.

- **Reload Swiss bulk densities.** All 14 RS powders take the bulk density of Reload Swiss's data sheets. RS14 had a
  placeholder of 900 g/l instead of about 320 g/l, so its case fill (load ratio) was shown at about a third of the real
  value.
- **Reload Swiss explosion heat.** The RS powders' data sheets give the explosion heat (3200-4350 J/g) and say they are all
  single-base; the records had assumed 4300 J/g (double-base) for most of them and 3800 J/g for RS14 and RS24. With the
  published values and refitted burn rates, the Physical model on Reload Swiss's own load data: rifle velocity error 5.9 ->
  6.2 % rms, pressure 12.6 -> 10.2 % (bias -7.5 -> -1.7 %); pistol velocity 6.8 -> 6.0 %, pressure 17.0 -> 13.6 %. Most powders
  get closer; RS14 in rifle cartridges (reduced loads) gets worse (velocity 18 -> 20 % rms, large straight-wall cases up to
  -27 %), so treat RS14 rifle results with care: at low case fill (below about 45 %) its rifle loads come out up to 30 % slow, as
  do Trail Boss's; the model does not yet describe how these porous, low-density powders gain velocity with charge. The 58 loads
  Reload Swiss has added to its online data since (308 Win., 44-40 Win.) are included, and 103 loads of the online data that an
  earlier import had missed (mostly start loads; 300 Win. Mag. and 7 x 64 with RS80, 416 Barrett, 44 Rem. Mag. with RS14). Loads with RS powders give somewhat different velocities and pressures than before.

## 0.20

### Added and changed

- **Measurements: use or leave out a series.** Each series has a "Use this series" checkbox. A series that is switched
  off stays in the load but is left out of "Fit to measurements" and of a `*.grtload` export (the original does not
  know the flag); the series list marks it "(not used)".
- **Measurements: weather per series.** Temperature, air pressure and humidity of a session are stored with its series
  (optional, shown in your units). They are only recorded; the simulation does not use them.
- **GRT files keep the original's model.** A `*.grtload` is calculated with GRT Original and the burn values in the file,
  so the results stay close to what Gordon's Reloading Tool shows. The new setting "Force the selected model for GRT
  files" (Settings > Solver, off by default) uses the selected model for them instead; it is a new setting, an earlier
  value is not carried over. Its banner "Powder values differ from the database" is not shown for GRT files with GRT
  Original.
- **Save As `*.csrload` converts a GRT file.** The load takes the database's current powder values (and the physical
  burn values) so it simulates correctly with the selected model when opened again; charge and other settings stay.
  If the database's powder values were applied to an opened `*.grtload`, they are not written back to a `*.grtload`:
  the file keeps the values it came with.

## 0.19

### Added and changed

- **Languages.** Spanish, Swedish and Norwegian (Bokmål) join German, French and Italian, with flags in the language
  menu; the system languages "no" and "nn" select Norwegian. German, French and Italian got the strings that were
  missing (case volume, V0 column error, About header, license).
- **Input panels:** the tooltip of each field says what it means and how it changes the result, with the file key in
  small print below. Translated into all six languages.
- **Garmin ShotView import** (Measurements): the Excel export (`.xlsx`) is read directly, one sheet per session, which
  becomes one series.
- **Bullet data.** Barnes TAC-TX 32470 (6mm ARC 90 gr) and TTSX 30187 / 30188 (.224 55 / 62 gr).
- **Cast lead bullets in pistol and revolver cartridges (Physical Model)** slide with half the stress of a jacketed
  bullet, as lead bullets in rifles already did (0.45 x). Fitted on the lead-bullet loads of the Lyman Reloading
  Handbook 50th edition and the MidwayUSA LoadMap: velocity rms 8.3 % to 7.4 % (the model was 4.2 % too slow, now 2.0 %),
  peak pressure unchanged. Rifle, shotgun and jacketed loads, and the Original profile, are unchanged. Cast bullet
  lengths are still estimated, so cast loads stay less accurate (9 to 11 % velocity rms) than jacketed ones.
- **Powders.** New records for Hodgdon HS-7 and IMR SR 7625, fitted to 1,195 and 849 published loads (velocity error
  11.6 % and 7.3 % rms, pressure 27.9 % and 17.7 %: handgun powders, use with more caution).
- **Load data.** The Hornady Handbook 10th edition (8,609 new loads), the Lyman Reloading Handbook 50th edition
  (6,104 jacketed and 4,432 cast loads, with pressures) and the MidwayUSA LoadMap ladders for 9 mm, .357 Magnum,
  .44 Magnum and .45 ACP (26,565 loads with pressures) were added to the loads the powders are fitted to. The
  rifle and pistol powder values stayed (a refit changed the pistol pressure error from 15.5 % to 13.1 % but the
  velocity error from 8.4 % to 8.9 %, which is no gain).

## 0.18

### Added and changed

- **Physical Model refitted, rifles and handguns separately.** All constants of the model (burning law, gas column,
  friction, case-neck tension, heat loss, primer, ignition) were fitted together with every powder's burn values,
  once on the rifle loads and once on the pistol and revolver loads, so each class now has its own set. Peak pressure
  against the published loads: rifle 11.64 % rms (before 12.57 %), pistol and revolver 14.78 % (before 15.02 %);
  velocity rifle 4.36 % (before 4.21 %), pistol and revolver 7.77 % (before 7.72 %). Pistol and revolver loads also
  gain more velocity from the start to the maximum load, closer to the manuals; rifle loads gain a little less
  (about 1 % less velocity from the start to the maximum charge of a table). Shotgun loads are not concerned.
- **Bullet jump (Physical Model).** After the refit, a bullet seated off the lands was held only by the case neck until
  it reached the rifling: a 1 mm jump lowered the peak pressure by about 20 % and the velocity by 5 %. The start
  resistance holds it again during the free run (a jump of 0.5 to 4 mm: 1 to 3 % less pressure); loads without a jump
  are unchanged.
- **Bearing surface of the bullet (Physical Model).** The friction of the bullet in the bore acts on its bearing
  surface, the cylindrical part between the nose and the base. Until now the nose was taken as one calibre long; it
  now follows from the bullet's weight and length. That roughly halves the bearing surface of a spitzer and makes
  that of round- and flat-nose pistol bullets longer (a 9 mm 115 gr FMJ: 7.5 mm instead of 5.0 mm), as on the real
  bullets. The friction stress is refitted to it, separately for rifle and for pistol and revolver cartridges, and so
  are the per-caliber burn factors and 16 powders. Against the published loads: rifle 4.20 % velocity and 12.38 % peak
  pressure rms (before 4.15 % / 12.28 %), pistol and revolver 7.75 % / 15.05 % (before 7.93 % / 14.96 %); shotgun
  loads are not concerned. Loads with long-nosed rifle bullets change most.
- **Peak pressure (Physical Model)** is the highest pressure the calculation reached, no longer the highest point of
  the drawn curve, so it no longer depends on the number of curve points (up to 0.4 % higher for fast powders).
- **Measurements: ignore a shot and add a remark.** An ignored shot stays in the series but is left out of the
  statistics, the chart mean, the report and the powder fit, and is drawn hollow in the chart. Each shot can carry a
  remark. Both are kept in the `.csrload`; the *.grtload export leaves the ignored shots out.
- **Labradar import** reads another Labradar CSV format, with more columns and the velocity unit only in its
  *Stats* lines (contributed by fzahn). A *Stats* value with a decimal comma no longer hides the unit.
- **Result cards** show the value in the other unit system in small type below the number: imperial below a metric
  value, metric below any other unit (pressure, velocity and energy).
- **Bullet data.** Solid-copper bullets (Barnes XPB, Lehigh, Cutting Edge, MonoFlex, Naturalis and others) were
  estimated as lead-core bullets and came out about 20 % too short; 23 records are re-estimated. The start pressures
  of the bullet records follow their construction, and 162 bullets with a validated length have their own start
  values fitted to the published loads (rifle peak pressure 12.68 % to 12.24 % rms).
- **Load data.** Hodgdon's Reloading Data Center (308 Winchester) and fixes to the matching of the tables' bullet
  names to the records (pistol peak pressure 18.0 % to 14.1 % rms on the affected loads). Loads that one guide copies
  from another are counted once. Refitted powders: Accurate LT-32, Vihtavuori 3N37, W760, Accurate No. 9, Longshot,
  WSF, IMR 7828 SSC, Alliant 2000-MR, Reloder 17 and Lovex D073.4.
- **Window title** shows the program version.

## 0.17

### Added and changed

- **Start pressure of pistol and revolver loads: your changes count.** For these cartridges the Physical Model starts
  the bullet at no less than 0.3 times the permitted pressure, and that floor swallowed every change of the
  *Additional Start Pressure* or the *Primer* below it. The changes are now added on top of the floor, bar for bar
  (+50 bar additional start pressure: the bullet starts 50 bar higher). A load that you have not changed gives exactly
  the old result, so the published-load accuracy is unchanged (pistol and revolver 7.81 % velocity and 16.21 % peak
  pressure rms). Selecting another projectile makes its start pressure the new reference.
- **Pressure of Vihtavuori powders.** Vihtavuori publishes no pressures, so the burn form of its powders was fitted
  with the C.I.P. limit as the pressure of the maximum loads. Against measured pressures that came out 16 to 50 % too
  high at the right velocity (DEVA N140 +16 / +22 %, N320 +18 %, a .357 Magnum load with N110 +50 %). 18 Vihtavuori
  powders now take the burn form of a similar powder with measured pressures and only their burn rate is fitted to the
  published velocities: N110 +50 % to +15 %, N140 +16 / +22 % to +7 / +12 %, N320 +18 % to +3 %. The published loads
  stay as they were (rifle 4.03 % / 11.84 %, pistol and revolver 7.81 % / 16.21 % velocity / pressure rms). The list
  and the references are in `analysis/form_references.json` and are used by every refit.
- **File format 2.** `.csrload` files carry the hidden reference of the additional start pressure (`psref`).
  Loads of format 1 and of the original open as before: the start pressure they have when opened is the reference.
  The reference is left out of the *.grtload export.
- **Labradar LX.** Report files of the Labradar LX, from the device and from the iOS app, are imported.
- **Measured load.** The Measurements data now include a .357 Magnum N110 load from a proof house (150 mm
  manometer barrel, 2174 bar) and the refit scripts check it.

## 0.16

### Added and changed

- **Bullet material.** Projectile records and loads have a *Material* field: jacketed (the default) or lead (cast,
  swaged). In the Physical Model a lead bullet in a rifle cartridge slides with 0.45 times the friction of a jacket;
  against the loads of the Lyman Cast Bullet Handbook (3rd and 4th edition) the rifle cast loads improve from 7.24 %
  to 6.12 % velocity rms (pressure median +15.6 % to +10.3 %). Pistol and revolver cast loads gain nothing and keep
  the full friction; shotgun loads are not concerned. Older loads open as jacketed and give the same results; the
  field is left out of the *.grtload export. 61 project records of unplated lead bullets are marked.
- **Refit with the Speer Reloading Manual #14** (9,360 loads): the physical burn values of IMR SR 4759, Alliant
  Green Dot, Hodgdon H870 and Universal, IMR 4198, Accurate 1680 and No. 7 and Vihtavuori N340 are 2 to 14 % lower.
  Rifle 4.30 % to 4.27 % velocity rms against the published loads, on Speer's web data (not used by the fit)
  5.08 % to 4.87 %; pistol and revolver unchanged at 7.89 %. The Original profile and the accuracy table are not
  affected.
- **Line icons** on the four result cards.

### Fixed

- **.416 Barrett case dimensions.** The record had only the Wikipedia values and some were wrong (overall length,
  case head dimension). It now carries the full C.I.P. Tab I sheet (revision 2025-05-13): body and shoulder lengths,
  angles, pressures and all chamber dimensions, so the cartridge and chamber drawings are complete.
- **Cartridge drawings of 16 Wikipedia-sourced rifle calibers** (6 mm Creedmoor and Rem., 6.5 Grendel, 6.8 Western,
  22 / 26 / 27 / 30 / 33 Nosler, .222 Rem. Mag., .224 Valkyrie, .264 Win. Mag., 277 SIG Fury, .280 Ackley Improved,
  .30 Rem. AR, .35 Whelen) had no shoulder: the body and shoulder lengths, shoulder angle, extractor groove and rim
  thickness are now taken from the SAAMI Z299.4 drawings.
- **Tapered C.I.P. cases without a shoulder** (6.5 x 70 R, 6.5 x 58 R, 8 x 72 R, .32-40 and others) are drawn as the
  cone up to L2 instead of a straight wall.

## 0.15

### Fixed

- **Peak pressure jumped with the barrel length** for pistol and revolver cartridges in the Physical Model: between a
  15" and a 16" barrel a .357 Magnum load fell from about 54,000 to 36,000 psi (issue 11). The higher start pressure
  of these cartridges now holds in every barrel; the carbine loads of the manuals (.357 Magnum, .44 Rem. Mag. and
  .45 Colt at 16" to 20") need it as well. Pistol and revolver loads overall: 7.94 % to 7.83 % velocity and 16.1 % to
  16.0 % peak pressure rms against the published data. The burn rates of ADI AR2205, IMR 4227, Vihtavuori N105,
  Winchester W540 and W571 and Accurate 8700 were refitted with the new rule (1.6 to 3.5 % lower).

## 0.14

### Added and changed

- **Charge tab.** A fourth input tab after *Propellant* with large fields for the propellant charge, the number of
  ladder steps and the charge step, a grain/gram switch for the charge and the step, and a table of the ladder's
  charges, maximum pressures and velocities (click a row to show its curve). It edits the same fields as the
  propellant table.
- **Gun weight in the New load dialog**, so a new load has recoil figures without editing the file afterwards.
- **Sebert factor.** New loads start with 0.25. The Physical Model keeps its calibrated share of 1/4 for the gas whatever
  factor the load holds (the older files' 0.5 would have given 14 % less peak pressure, issue 10); the Original and
  Tuned profiles and the recoil figures use the load's factor.
- **Chronograph import** accepts thousands separators in speeds (Xero CSV `1,397.6`).
- **New records.** Nine calibers (.22 BR Rem, .22 K-Hornet, .338-06, 6.5-06, 6.5-284 Win, 6.5 mm TCU, 7 mm TCU,
  7.7x58 Arisaka, 8mm-06) and 22 propellants (among them Hodgdon H450 and H870, Accurate 8700 and the Norma
  powders) from the Hornady, Lyman and wildcat handbooks and the maker guides; the dimensions of the calibers are
  read from the books' drawings.
- **Refitted physical powder values** with the Hornady, Lyman and Lee loads: 69 powders adopted, 32 powders have
  their first physical entry. Against about 92,700 published loads: rifle 4.53 % to 4.18 % velocity and 12.6 % to 11.9 %
  peak pressure rms, pistol and revolver 8.20 % to 7.93 % and 16.4 % to 16.1 %. The Original profile and the
  accuracy table are not affected.
- **Shotshell powders.** IMR 700-X, 800-X and SR 4756, Winchester WSL, Hodgdon WSF and Alliant e3 have shotshell
  records (before, a shotgun load with them was 10 to 30 % low in velocity and up to 60 % low in pressure). Over
  6,472 published shotshell loads the error is 3.5 % in velocity and 16.4 % in peak pressure (was 7.7 % and 27.7 %).

### Fixed

- **macOS:** the menu bar (File, Edit, View, Tools, Help) was missing; it is now the native menu at the top of the
  screen (the own title bar, if switched on, still holds it). The unit drop-downs in the property tables no longer
  show the cell's text through the box (issue 9).
- **Tests on Qt 6.12:** `tst_core` crashed because it ran without an application object; `tools/build.sh` works on
  macOS (no `nproc`).

## 0.13

### Added and changed

- **Powder names without spaces.** A file saved by the original program names a powder `RS 40`, the project data
  `RS40`: the physical burn values and the notice "Powder values differ from the database" now find the project's
  record of such a load (affects the ReloadSwiss RS series, ADI AR 22xx, Vectan Ba 9 / 10, Reloder 10X, StaBALL 6.5).
- **Refitted physical powder values**, and the gas share wording: 1/4 is the volume-average share (1/3 for the kinetic
  energy changes no fit result).
- **Bulk densities.** 152 propellant records have a sourced bulk density instead of the 900 kg/m3 default: the
  maker's guides (Vihtavuori, Shooters World, Lee, Nosler) or the original program's record, collected by
  github.com/fbastin/tireur_reloaded. The source is in the record's description. The solver uses the bulk density
  only for the load ratio and the charge-too-high check, not for velocity or pressure.
- **Projectile data.** Sax: all 89 bullets of the maker's own listing (sax-munition.de) with part number, length, BC
  and diameter, validated; they replace the 64 estimated ones. Lapua: lengths, base data and BC of 126 bullets from
  the maker's bullet file. Seven bullets of LOS, GECO and H&N measured with a caliper. Hornady ELD Match 26177: length
  33.274 mm as Hornady lists it, was 32.8 (issue 8).
- **Caliber.** 375 XLR is a C.I.P. cartridge.

## 0.12

### Added and changed

- **Bullet lead time (BLT) and optimal barrel time (OBT).** The results, the report (`result.BulletLeadTime`,
  `result.OptimalBarrelTime`, `result.OptimalBarrelNode`) and `csr_sim` show the time from 10 % of the peak pressure
  to the muzzle and the nearest node of Chris Long's OBT master model (nodes 0 to 24.5 with the original's half
  nodes); it reproduces the original program's values.
- **Result panel.** Maximum pressure, muzzle velocity, projectile energy and barrel time as large cards, the other
  results in three groups (Barrel, Projectile, Propellant); the overpressure warning stands above the results.
- **Themes.** New color schemes Gruvbox Light and Dark, Nord, Dracula, Catppuccin Latte and Frappé
  (*View ▸ Theme*, `--theme`). *Light* is now a fixed light scheme on a dark desktop too, *System default* follows
  the color scheme of the operating system (Qt 6.5 and later), and the category rows of the property tables follow a
  theme change.
- **Start pressure and primer.** The start pressure of a load is again the original's value: 250 bar plus the
  *Additional Start Pressure*, without the -400 to 400 bar limit of 0.11. Only the Physical Model adds the
  difference between the primer type's start pressure and 250 bar; the Original and Published models get the
  load's start pressure unchanged. A `.grtload` keeps its start pressure exactly (0.11 changed it for bullets far
  from 250 bar, the original's records go from 20 to 950 bar). A load of 0.11 that was converted from an older file
  can show a different start pressure in the Original model (Small Pistol: 196 bar less).
- **Loads without a caliber record.** A `.grtload` from another tool that has no `<caliberfile>` block gets the
  caliber record it names (*CaliberName*) from the database: cartridge drawing, primer and the pistol calibration
  work for it (issue 6).
- **Table search.** The records that match the query best are listed first: the whole cell, then its beginning,
  then somewhere in it.
- **Projectile data.** 593 validated bullets (was 420): the Berger reference chart (111), Federal's published
  lengths (29) and Fox's bullet file (33 Classic Hunter, with BC). Lengths measured on the makers' product pictures
  for Sierra (127), Norma (51), Lapua (30) and Hornady; Federal BCs and a Brenneke BC table. New: Hornady XTP 35571
  and 5 GECO bullets of the maker's reloading list (Hexagon .357/.431/.451, JHP and FMJ .451).
- **Propellants.** New records with physical burn values: Hodgdon H414, IMR 4007 SSC, IMR 7977 and Supreme 780. The
  powder fit now also uses Barnes' load data (3,904 loads) and the H&N load tables; a search over several start
  shapes changed the burn values of Alliant 4000-MR, Reloder 26, TS 15.5 and IMR 7977, the other powders were
  already close to their best values.
- **Caliber.** 375 XLR (9.52 x 70).
- **Import bullets.** A bullet that is listed twice in a file is imported once, and a file is imported completely or
  not at all.
- The record export adds `.json` also to names with a dot (`9.3x62`); the search is faster in large tables.

## 0.11

### Added and changed

- **Primer per load.** The Primer (small or large, pistol or rifle, standard or magnum, .50 BMG) of the
  *Cartridge & gun* tab gives the start pressure; the old start pressure value is now the *Additional Start Pressure*
  (-400 to 400 bar) on top. A new load takes the usual primer of the caliber (484 caliber records have one) and its
  additional start pressure from the bullet record; loads of earlier versions keep their start pressure. Fitted to
  14,547 Hodgdon loads: Large Rifle 250 bar, the others 230 to 450 bar. Rifle pressure rms over all published loads
  12.62 to 12.54 %, velocity unchanged; pistol and revolver loads start at 0.3 x Pmax at least, so there is no change.
  Files exported as `.grtload` contain only the sum.
- **Measured pressure loads.** Eight DEVA protocols and one Beschussamt Muenchen test (.458 SOCOM) are used in the
  powder fit. N340 was refitted with its 9 mm Luger loads, N120 with a better starting shape (.458 SOCOM peak pressure
  +72 % to +17 %), and the form functions of 27 powders without published pressures were refitted from several start
  shapes. Velocity rms over all published loads: rifle 3.48 to 3.46 %, pistol 7.14 to 7.10 %.
- **Report: twist length and bullet jump.** New placeholders `work.twistlen` and `work.gjump`, shown next to the
  barrel length in the default template.
- **Sebert factor.** Every value from 0 to 1 (0 included) is kept as loaded and used as it is by all models; the
  Physical Model no longer takes 0.5 for 0 in propellant impulse and recoil. Values outside 0 to 1 become 0.5, the
  property panel accepts 0 to 1 only.
- **File names.** *Export report as PDF* adds `.pdf` and the record export `.json` to a name without that suffix.
- Barnes TTSX 30642 got an estimated boat tail.

## 0.10

### Added and changed

- **Bullet file for manufacturers (`.csrbullets`).** Makers can publish the data of their projectiles as one
  JSON file; *Database ▸ Projectiles ▸ Import bullets* adds them to the user's own records (nothing is sent
  anywhere). Format and an example: `docs/BULLET_FILE.md`, `docs/examples/example.csrbullets`.
  `bul_to_json.py` converts QuickLOAD bullet files.
- **Projectiles: "Validated" column.** A new boolean field marks bullets whose length was measured on the
  bullet or checked against the original's database (420 records); it is shown as a green check mark (yes) or
  a red cross (no).
- **Projectile database: 3,010 bullets from 51 makers.** New: 52 Hasler monolithic copper bullets, 230 Styria
  Arms AERO and 33 Balistix bullets (from the makers' bullet files), 214 bullets of the grauwolf.net listing that
  were missing (15 new makers). The lengths of the estimated records (Barnes, Brenneke, Hornady, Lapua, LOS, PPU,
  RWS, Sierra) were recalculated, and 142 more bullets got a base type.
- **Physical Model: burn-rate factor per rifle caliber.** 71 rifle calibers with at least 60 published loads now
  carry a factor on the powder's burn rate (0.92 to 1.21) like the pistol and revolver calibers did. On powders
  left out of the fit: rifle velocity 3.79 to 3.29 % rms, peak pressure 13.1 to 12.6 %. Pistol and revolver
  figures are unchanged. A higher start pressure and a factor on the case volume were tested and not adopted
  (`docs/ACCURACY.md`).
- **The report footer shows the program version** (key `app.version` in the default template).
- **No ellipsis on button labels** (for example "Import bullets", "Export").
- **User manual as a web site.** The manual chapters (`docs/manual/ug_*.md`) are built with MkDocs into a web
  site and a PDF; the site is published to GitHub Pages when a version tag is pushed
  (`docs/build/README.md`).

## 0.9

### Added and changed

- **Physical Model: new gas equations.** The gas column is treated with the classical Lagrange share
  (1/4 of the charge moves with the bullet) and the powder burns at the breech pressure; the part of
  the bullet's ogive seated in the case is counted with its real volume and the free run is no longer
  counted twice in the gas volume. The primer releases its energy over about 0.05 ms and the chamber
  walls are at the load's powder temperature.
- **Physical Model: own start resistance for rifles and handguns.** With one setting for all
  cartridges no variant improved both classes. Rifles now use 1.2 x the start pressure decaying over
  2 mm, pistols and revolvers (C.I.P. table IV) 0.6 x the start pressure over the bearing length as
  before. Against the published loads: rifle velocity / peak pressure 4.00 / 13.85 to 4.00 / 13.13 %
  rms, pistol 7.15 / 16.86 to 7.13 / 16.66 %. The agreement with the original program's reference runs
  got worse (peak pressure mean 29 to 40 %); the GRT Original model is unchanged. The constants
  `engravingPressure_bar` (absolute engraving pressure), `engravingLength_mm`, `neckStress_MPa` (case-neck
  friction) and the handgun values `engravingShareHandgun` / `engravingLengthHandgun_mm` can be set with
  `csr_eval --set`; the tests that led here are in the Solver model chapter of `docs/SOLVER.md`.
- **Powder values refitted without invalid loads.** 369 published loads whose pressure was more than
  45 % off the simulation (misread or invalid, mostly Reload Swiss, Hodgdon and ADI pistol) were taken
  out of the sample data and kept in `samples/invalid/invalid_samples.csv`; Ba of 173 powders was
  refitted. 40 of the 193 powders carry an effective grain geometry (ball or single-perforated cylinder)
  instead of the cubic form function; the values are fitted to the form function, not measured.
- **New developer tools.** `csr_dbeval` simulates loads made of records of the original's database
  by id. `analysis/compare_grt_published.py` compares GRT Original with published pressures using the
  original's own records; `analysis/compare_physical_published.py` compares the shipped powder values with
  published loads for rifle and pistol separately, for two builds side by side;
  `analysis/filter_published_outliers.py` finds and moves invalid loads.
- **Shorter label for the extra friction.** The property panel shows "Bullet friction"
  instead of "Special Bullet Resistance Inside The Barrel" (German, French and Italian
  as well); the German, French and Italian translations have no unfinished entries left.
- **User manual included.** The AppImage and the Windows zip contain the manual (PDF);
  *Help ▸ User manual* (F1) opens it.
- **Windows: the Visual C++ runtime is bundled**, so the program no longer depends on the
  version installed on the PC.
- **Windows: icon and version information in the program file.**

### Fixed

- **The cartridge drawing uses the load's case length** (issue #3). It took the case length from the
  caliber record, so a trimmed case was drawn too long and the overall length shifted by the same
  amount.
- **Property panel: the values are visible without scrolling** (issue #2). The default
  column widths followed the panel before the table had its new size, so the property
  column took the whole width; they now follow the table itself.
- **`csr_sim` gives the same results as the program.** The command-line simulation did not
  have the project's physical burn values and pistol / revolver caliber factors built in,
  so loads without stored burn values (every `.grtload`, older files) were calculated with
  the scaled record burn rate: for example 4,711 bar instead of 3,881 bar for a .308 Win.
  load.
- **A large negative extra friction no longer multiplies the pressure** in the GRT models:
  its effect is limited to half the pressure force (the original's database goes down to
  -100 bar, about 3.5 %).

## 0.8

### Added and changed

- **The friction unlock switch is gone; the extra friction always applies.** The "unlocked
  friction" row is no longer shown, and a bullet's extra friction (`gfriction`, bar) acts
  whether or not an old file has it switched on. Older loads with a non-zero friction and
  the switch off now include that friction in the result. A `.grtload` export still writes
  the original's switch as on, so the original program applies the friction too. Negative
  values stay possible: the original's database uses them for low-friction bullets
  (Peregrine -100 bar, TPM -80 to -95 bar).
- **Own start pressure and friction for 362 rifle bullets.** For every published load with a
  pressure, the loads more than 5 % off in velocity or pressure are swept over start pressure
  (50 to 500 bar) and friction (-100 to 150 bar) in steps of 5 bar, and each bullet takes the
  median of its loads (`analysis/fit_bullet_start_values.py`, bullets with at least 8 loads).
  Checked on powders that were not used for the fit: velocity error 3.9 to 3.5 %, pressure
  error 25.1 to 23.7 %, loads more than 5 % off in pressure 68 to 59 %. Bullets that also
  appear in pistol or revolver loads are left out (their start pressure is set by the solver).
  Existing loads keep their stored values until the bullet is selected again.
- **`csr_eval` takes per-row `gpressure` and `gfriction` columns** (for the fits).

## 0.7

### Added and changed

- **Vihtavuori powders refitted with the C.I.P. limit.** The physical burn values of
  26 Vihtavuori powders (rifle N130-N170 and N530-N570, pistol and fast powders
  24N41, N105, N110, N120, N320, N330, N340, N350, 3N37, 3N38) are fitted to the
  published velocities and to the cartridge's C.I.P. maximum pressure minus
  50 bar for every maximum load, which the Vihtavuori tables give instead of
  measured pressures. The 16 rifle powders: over their 3,996 maximum loads the
  model now stays at 0.98 of the limit on average (before 1.07), loads more than
  20 % over the limit drop from 729 to 154, and the velocity error stays at
  3.2 % rms. The pressure of one load still scatters by about 12 % (for example
  a 178 gr bullet with a compressed charge of N140 in .308 Win.: 4,660 bar
  instead of 5,050 bar, limit 4,150 bar). The 10 pistol and fast powders were
  at 1.24 of the limit on average and are now at 0.93 (loads more than 20 % over:
  269 of 511 before, 34 now); their velocity error falls from 12.9 % to 8.0 %
  rms, still much worse than for rifle powders. N310, N32C and 20N29 have too
  few loads and keep their record values. Existing loads keep their stored
  values until the propellant is selected again.
- **Rottweil, Alliant and Vectan powders refitted with the C.I.P. limit.** Their
  tables give no pressures either, so the 40 powders (5 Rottweil, 26 Alliant,
  9 Vectan) are fitted like the Vihtavuori ones: the maximum loads count as the
  cartridge's C.I.P. limit minus 50 bar. Mean calculated pressure of the maximum
  loads / limit: Rottweil 1.09 to 0.98, Alliant 1.12 to 0.97, Vectan 1.42 to 1.01;
  loads more than 20 % over the limit: 73 to 9, 471 to 37 and 164 to 36. The
  velocity error rises a little (Rottweil 3.5 to 3.6 %, Alliant 3.9 to 4.5 %,
  Vectan 6.1 to 7.2 % rms). The American Alliant loads are limited by SAAMI, which
  differs from C.I.P. for some pistol cartridges. Alliant American Select, Red Dot, 1200-R and
  Reloder 33 have too few loads to fit the burn shape and use the median.
- **Maker names of the Rottweil and Reload Swiss records match the original database.**
  The project records were called "Rottweil" and "Reload Swiss", the original
  database "RWS-Rottweil" and "ReloadSwiss", so loads made with the original's
  records (maker "RWS-Rottweil", e.g. R904) found no record of the project and the
  powders were listed twice. The project records now use the original's spelling.
  Loads saved with the old names ("Rottweil", "Reload Swiss") no longer match the
  project records; select the propellant again to update them.

## 0.6

### Fixed

- **Windows: crash when creating or opening a load.** The program stopped as soon
  as it needed the physical burn values of a propellant, on PCs whose Visual C++
  runtime (msvcp140.dll) is older than the compiler of the release build. The
  Windows build no longer uses the mutex constructor that fails with the older
  runtime.
- **Exporting a record no longer shows a false warning.** The check for the
  project's database ran on the database row, which also holds `id`,
  `geloescht` and `source`, so every export of a caliber, projectile or
  propellant warned that these "must not be in the file" or were an "unknown
  column". The exported file was always correct; only the check was wrong, it
  now looks at the record as it is written.

### Added and changed

- **Simulate from the command line.** The new program `csr_sim` runs the solver
  without a window and prints the results of one or several loads as a table,
  CSV or JSON (maximum and muzzle pressure, velocity, energy, burnt fraction,
  ladder steps, ...), optionally with the pressure/velocity curve as CSV. The
  charge and the ladder can be overridden and the solver model chosen. The
  exit code tells scripts whether every simulation succeeded. See the manual
  (Command-line options) and `docs/CHEATSHEET.md`.
- **Shotshell powders of Vihtavuori** — burn-rate records (lot "shotshell") for
  N320, N340, 3N37, 3N38 and N105, fitted to Vihtavuori's 2020 shotgun tables
  for 12/76 (3") lead and steel shot, 48 start and maximum loads in all. They
  are used for shotshell loads only; rifle and handgun cartridges keep their
  existing records. In shotshell mode the velocity error of these powders on
  those loads falls from 13.5 % to 3.0 % rms (bias -10.6 % to -1.0 %). Fitted on
  lead only and tested on steel it is 4.4 %, the other way round 2.2 %.
- **Pressures of these powders are not validated.** Vihtavuori publishes none
  for these loads, so the records carry a low quality (0.05). Maximum loads
  come out at about 440-1,130 bar in the model, a few steel loads slightly
  above the 1,050 bar C.I.P. limit. Check every load against the
  manufacturer's current data.
- **Steinbock Precision bullets** — 11 boat tail bullets in .264, .277, .284,
  .306 (7.5x55), .308, .323 and .338 with weight, length, base diameter,
  boat-tail length and G1 ballistic coefficient. The two .308 165 gr bullets
  (standard and Magnum) are separate records because their BCs differ.
- **Alliant rifle, pistol and revolver powders** — 26 new propellant records
  from the recipes of Alliant's online Reloader's Guide (1,522 maximum loads,
  211 pistol / revolver and 605 rifle recipe pages): Reloder 7, 10X, 15, 16,
  17, 19, 22, 23, 25, 26 and 33, 2000-MR, 4000-MR, AR-Comp, TS 15.5, Varmint,
  1200-R, 2400, Bullseye, Unique, Power Pistol, BE-86, Sport Pistol, Blue Dot,
  Red Dot and American Select. Burn rates and the physical model's burn values
  are fitted to the published velocities: about 2-4 % rms for the rifle
  powders, 3-10 % for the pistol and revolver powders (Bullseye, 2400 and Blue
  Dot are the least accurate). Alliant publishes no pressures, so the records
  have a low quality, and whether a powder is single or double base is assumed
  from the fit. Check every load against Alliant's current data.
- The database now has 245 propellant records, and the physical model has burn
  values for 183 powders.

### Project

- All C++ source files carry a GPL-3.0-or-later license header.
- `csr_eval` (developer tool): new `shot_density` column for steel shot, and
  the "shotshell" powder records are used for shotshell rows only, other rows
  use the regular records. Pistol and rifle fit figures may change slightly.
