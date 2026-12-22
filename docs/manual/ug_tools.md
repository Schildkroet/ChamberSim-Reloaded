
# Tools

## Burn rate table

**Tools** → Burn rate table… compares propellants by burn rate, brisance
($B_r$), progressivity ($B_p$) and the combined value ($B_{rp}$). These
factors are derived from the powder’s $B_a$, explosion heat, $k$ and the
form-function values; the solver does not use them.

## Powder search

**Tools** → Powder search… simulates the current load with every
propellant of the database and lists, for each one, the largest charge
that stays within your limits. Only the powder and the charge change;
case, bullet, seating depth and barrel are those of the load.

- Maximum pressure: starts at the pressure of the load and cannot be set
  above the permitted pressure of the cartridge.

- Muzzle velocity (optional): lists the charge that gives this velocity
  and leaves out the powders that cannot reach it.

- Load ratio: how full the case has to be and may be.

- Burnt at the muzzle: leaves out powders that burn too slowly for the
  barrel.

- Only powders with a similar burn rate: compares the combined burn factor
  with the one of the load’s powder.

Each powder appears once, with its newest lot. Click a column to sort. Use
in this load puts the selected powder and its charge into the load;
**Edit** → Undo brings back the previous ones. With a load ladder, the
charge found is the largest step. The search is not available for
shotshells.

> [!WARNING]
> The charges are simulated, not tested loads. Compare every charge with
> published load data and start well below it. Powders marked with \* have
> no values of their own for the Physical Model and are less accurate.

## Unit converter

**Tools** → Unit converter… converts between the units of the common
quantities, for example grains and grams or bar and psi.
