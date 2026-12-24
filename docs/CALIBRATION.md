# Calibration

Six numbers may be calibrated. There is one set for every engine, and none is tied to an engine.

| Constant | Range allowed | Why that range |
|---|---|---|
| Turbulence intensity, times u' in the flame | 0.5 to 2 | u' near top centre is 0.4 to 1.2 mean piston speeds in measured engines (Heywood, *Internal Combustion Engine Fundamentals*, ch. 8.3) |
| Turbulence decay, times the dissipation rate | 0.5 to 2 | order-one constant of the energy cascade |
| Wall heat, times Woschni | 0.8 to 2 | Woschni was fitted to diesels; published multipliers for spark ignition engines run from about 1 to 2 |
| Friction A | 0.2 to 0.6 bar | Chen-Flynn, commonly 0.35 to 0.5 bar |
| Friction C | 0.04 to 0.12 bar/(m/s) | Chen-Flynn, commonly 0.09 |
| Valve discharge, times the lift curve | 0.85 to 1.15 | scatter between published four-valve heads |

## Log

- Before any engine run: all at 1.0 except wall heat 1.3 (a middle value, to be settled on the K20A2). Friction A 0.4 bar and C 0.09 bar/(m/s).
- Stage 5's firing order test runs every engine file, the F20C included, for two cycles at 3000 rpm on a coarse grid with fixed spark. It checks angles only. No F20C pressure, torque or power was looked at.
- First K20A2 sweeps, starting constants: 154 lb-ft at 6000 rpm and 202 hp at 8000 rpm, but cycles repeated only every third cycle. Entry losses at square pipe ends and at junctions were added.
- Before any F20C performance run, one estimate was corrected on both Hondas together: the passages inside the muffler now have 1.5 times the pipe area and the tail has the pipe's diameter. With one narrow internal tube the collector sat 0.7 bar above the outside air; exhausts of this power are usually at 0.3 to 0.4 bar.
- Crevices were added to the cylinder: 1.5% of the clearance volume holds 5 to 9% of the charge at peak pressure, cold. A physical part, the same rule for every engine.
- A wrong answer in the pipe ends was found and fixed. When a pipe emptied into a pressure less than about 0.6 of its own, the search for the face speed went past the speed of sound and settled on a flow 20 to 25% too small. It made two different steady states possible at one speed (201 or 191 hp at 7500 rpm) and caused the cycles that repeated only every second or third time. The new stage 4 test "Strong outflow" compares with the exact expansion fan: 21 to 24% off before, 0.3% after. **All K20A2 numbers above this line were computed with that error.**
- K20A2 fit, 70 trials inside the ranges above, scored on peak power, peak torque and their speeds, with a mild pull towards middle values. The best score was hardly better than the first trial (0.83 against 0.92), so the constants are not finely tuned. Rounded and frozen:

| Constant | Frozen value |
|---|---|
| Turbulence intensity | 1.0 |
| Turbulence decay | 1.0 |
| Wall heat | 1.7 |
| Friction A | 0.35 bar |
| Friction C | 0.07 bar/(m/s) |
| Valve discharge | 1.08 |

## F20C runs

Every run of the F20C for power or torque, in order. Its estimates were fixed in commit 7adef74, except the muffler passage and tail diameter noted above, which changed for both cars before the first run.

1. Commit f19f1b1, constants as frozen: **201.2 hp at 8250 rpm, 139.9 lb-ft at 6500 rpm.** Limits are 204 to 276 hp, 7500 to 9100 rpm and 130 to 176 lb-ft. Power misses by 1.4%, the rest passes.

### Physics corrected after run 1

- Collectors were still volumes, so gas arriving from a header lost its whole velocity. They now keep the momentum that points down the outlet. New stage 4 test "Collector": the loss agrees with Borda-Carnot, (1 - a)^2 velocity heads, within 0.004.
- The end correction for open pipe mouths (0.6 radii) was used for the inlet duct and the tail only. It now also holds for runner mouths in the plenum and pipes in the muffler.
- The knock model was checked, because it never limits the K20A2. In a CFR octane engine (600 rpm, spark 13° early, burn 10 to 90% in about 26°) it knocks with 5% of the charge left at a compression of about 9 for 100 octane and 6.7 for 90. The real engine is near 7.9 and 6.6. No fault found, nothing changed.
- A fault of my own while speeding up the pipe-end solver: a remembered slope could make the search stop on a wrong flow, and in some cases one cylinder then ran at vacuum. Two tests now catch it: stage 4 "Pipe end after a sudden change" and stage 5 "Every cylinder breathes". Both fail on the faulty code. Fits made with that code were thrown away.
- Since the physics changed, the six constants were fitted again, on the K20A2 alone, F20C not run in between. The path, with everything that was dropped:
  1. 1.6 / 1.1 / 1.7 / 0.21 / 0.093 / 0.93: fitted with the fault above. Dropped.
  2. 1.28 / 0.62 / 1.335 / 0.243 / 0.0828 / 0.93 (230 trials): put the K20A2 torque peak at 2750 rpm, outside the limit, and burned 10 to 90% in only 12 crank degrees at 2000 to 4500 rpm. Real four-valve engines take about 20 to 30. Dropped.
  3. The burn duration (about 25 to 27 degrees) went into the score, as a check on physics that the power figures can't give. 120 trials gave 0.90 / 1.005 / 1.454 / 0.222 / 0.0782 / 0.947. The K20A2 power peak then fell at 8000 rpm, just outside.
  4. A scan around that point for the set with the clearest peaks on the K20A2. Frozen:

| Constant | Frozen value | Allowed |
|---|---|---|
| Turbulence intensity | 0.9 | 0.5 to 2 |
| Turbulence decay | 1.0 | 0.5 to 2 |
| Wall heat | 1.45 | 0.8 to 2 |
| Friction A | 0.20 bar | 0.2 to 0.6 |
| Friction C | 0.086 bar/(m/s) | 0.04 to 0.12 |
| Valve discharge | 0.96 | 0.85 to 1.15 |

How firm this is: power and torque levels are well inside their limits, the two peak speeds are not. K20A2 power stays within 0.3 hp from 7500 to 8000 rpm, and torque at 3000 rpm is 0.15% below the peak at 6750. So both speed checks pass by about 0.1% of power or torque. The levels are a result; the exact peak speeds were chosen by the fit.

2. Commit fdc3fa7, constants 0.9 / 1.0 / 1.45 / 0.20 / 0.086 / 0.96: **200.3 hp at 8250 rpm, 143.2 lb-ft at 6250 rpm.** Power misses the lower limit of 204 by 1.8%, the rest passes. BTE 22.8 to 29.5%, exhaust 1105 K.

### Looked at after run 2, all on the K20A2

- **Heat to the intake air.** Port measurements give more heat transfer than the law for long smooth pipes. The runners already have 1.7 times that law. Nothing changed.
- **Knock.** The K20A2 never knocks in the model, not even on 88 octane, which no real 11:1 engine would stand. Along the end gas of 2000 to 6500 rpm the ignition table gives delays 1.6 to 2.4 times those of Douaud and Eyzat, which were fitted to knocking engines. The table follows the specified mechanism, which matches its reference data to 0.03%, so it stays. By Douaud and Eyzat's law the K20A2 would be knock limited at 2000 rpm (their integral reaches 0.99 with 8% unburned), not at 3000 (0.77) or 6500 (0.65). It can't explain the missing power. **A known weakness: the model knocks too late.**
- **Grid.** Cells from 12 down to 2.5 mm change K20A2 power by less than 0.5%. Not the cause.
- **Throttle.** Wrong physics, found and fixed: the inlet duct ended in a small volume before the plate, where the air lost its velocity head and had to be sped up again. A real duct runs straight into the throttle body. New stage 4 test "Throttle at the end of a duct" against exact nozzle flow: 19.7% too little air at 75% open before, 0.3% after. The K20A2 gained 1.3% power.

The same fit was then run again on the K20A2 with the same score, and the same rule for the last choice, the best margin of both peak speeds. Frozen for run 3:

| Constant | Frozen value | Allowed |
|---|---|---|
| Turbulence intensity | 0.9 | 0.5 to 2 |
| Turbulence decay | 1.0 | 0.5 to 2 |
| Wall heat | 1.5 | 0.8 to 2 |
| Friction A | 0.20 bar | 0.2 to 0.6 |
| Friction C | 0.094 bar/(m/s) | 0.04 to 0.12 |
| Valve discharge | 0.96 | 0.85 to 1.15 |

The K20A2 now gives 188.5 hp at 7750 rpm and 136.5 lb-ft at 6750 rpm. As before both speeds pass by about 0.1% of power or torque.

3. Commit 7d4d9f1, constants as in the table above: **198.2 hp at 8250 rpm, 141.6 lb-ft at 6250 rpm.** Power misses the lower limit of 204 by 2.8%, the rest passes. BTE 22.3 to 29.3%, exhaust 1102 K. The throttle fix gave both engines more air, and the K20A2 fit took it back as friction to hold the K20A2's peak speed.

The F20C has also run live in the window tests. Only its speed and computing load were printed there, never torque or power.

### Looked at after run 3

- **Valve flow against measured heads.** Owners' flow bench figures at 28 inches of water (forum posts, uncertain by about 5%) against the law in `valve_area`, multiplier 1.0:

| Head | Lift/diameter | Measured over law |
|---|---|---|
| K20A2 intake, one full table | 0.07 to 0.44 | 1.25 at the lowest lift, 1.17 to 1.18 elsewhere |
| K20A2 intake, four other benches | 0.36 | 1.03, 1.10, 1.11, 1.12 |
| F20C intake, two posts | 0.35 | 1.12, 1.15 |
| B18C intake | 0.04 to 0.15 | 1.08, 1.08, 1.02, 1.01 |
| K20A2 exhaust | 0.08, 0.17, 0.25, 0.34 | 0.62, 0.88, 1.09, 1.06 |

  So the true multiplier for full lift is about 1.1, and the fit chose 0.96. With 1.05, 1.10 and 1.15, wall heat 1.5 to 1.9 and friction C 0.094 to 0.12, 27 runs of the K20A2: up to 200 hp inside its speed limits, but the peak lies at 8000 to 8500 rpm in 26 of them, and torque peaks below 5100 or above 6900 rpm in all 27. **No set of the six constants found meets the K20A2's own speed limits and the measured valve flow together.** Something else must hold the real K20A2 back above 7400 rpm.

**The constants are frozen here.** See `BLOCKED.md`.

Sources for the flow figures: https://www.k20a.org/threads/flowbench-data-k20a2-head.10689/, https://www.k20a.org/threads/cfm-s-on-a-k20a2-head.64689/, https://honda-tech.com/forums/all-motor-naturally-aspirated-44/worth-porting-k20a-head-1340843/, https://honda-tech.com/forums/honda-s2000-5/k20-f20-power-diff-1773304/page2/, https://www.team-integra.net/threads/is-this-enough-flow-for-my-peak-whp-goal.70816/. Read as search results, not on the pages themselves.

4. Commit ac36949 and later, as part of `./check.sh --long` on fresh clones: physics and constants unchanged since run 3, same result, **198.2 hp at 8250 rpm, 141.6 lb-ft at 6250 rpm.** Every full check runs the F20C again; only a changed result gets a new entry here.

### Attempt 4: separate valve flow for intake and exhaust. Tried, not adopted

Run on the K20A2 and on stage 5's header engine only, constants as frozen. The F20C was not run with any of these.

| Change | Header 400 to 900 mm moves the torque peak | K20A2 power peak | K20A2 torque peak |
|---|---|---|---|
| none | +18 rpm | 188.5 hp at 7750 | 136.5 lb-ft at 6750 |
| intake flow × 1.09, the level most heads show | +13 | 193.8 hp, outside 6900 to 7900 | 139.9 lb-ft, outside 5100 to 6900 |
| exhaust flow shaped like the one K20A2 table | **-164, would pass** | 183.4 hp at 7500 | 137.7 lb-ft at 6000 |
| both | **-160, would pass** | 188.2 hp at 7250, 0.8% clear of the limit | 139.9 lb-ft at 6750, 0.4% clear |
| header friction × 0.7 / header heat × 0.7 | +23 / +16 | about the same | about the same |
| collector volume × 0.3 / × 2 | +22 / +22 | about the same | about the same |
| runner friction × 2 | +21 | 182.9 hp at 7750 | 133.8 lb-ft, outside |

The K20A2 exhaust table would fix the header test and give the K20A2 clear peaks. But other heads don't show its low flow at small lift. Measured over the law in `valve_area`:

| Exhaust side | 2.5 mm | 5.1 mm | 7.6 mm | 10.2 mm |
|---|---|---|---|---|
| K20A2, the one table | **0.62** | **0.88** | 1.09 | 1.06 |
| B18C, Portflow (may not be stock) | 1.02 | 1.18 | 1.19 | 1.17 |
| B18C, R&D Dyno | 1.18 | | 1.01 | |
| 4G63, first post | 0.93 | 1.00 | 1.02 | 0.95 |
| 4G63, second post | 1.12 | 1.20 | | |

So the law stays. Taking the odd table out of five because it gives the wanted answer would be shaping the result. **This is still the best lead there is:** a trustworthy exhaust flow curve of a stock K20A2 head, from 1 to 10 mm lift, would decide it. More sources: https://www.dsmtuners.com/threads/4g63-cylinder-head-flow-bench-results.170275/ and a B-series table found by search, both read as search results.


## Rotary engines

### Estimates, written before the first run of any rotary (R3)

Both Renesis versions use the same ones. Only ports, port areas, exhaust opening and redline differ, as the brief says.

| What | Value | Why |
|---|---|---|
| Intake runner | 420 mm, one per port, 1.1 times the port's area at the plenum and 0.95 at the port | Room between a side port and the plenum of a front mid-engined car. The real engine has a valve that changes their tuning near 7,500 rpm; that valve is not modelled |
| Header | 450 mm, 0.9 of the port area | Ports leave through the plates between the rotors; a short cast manifold |
| Exhaust port area | 19 cm² per rotor | Mazda says about twice the old peripheral port. That one spans 33 degrees of shaft by its timing, 11 of the housing, about 20 mm, by about 50 mm wide with round corners: 9.5 cm² |
| Port flow coefficient | 0.72 | Heywood gives 0.6 to 0.8 for ports |
| Plugs | leading 100, trailing 72 degrees along the housing, waist at 90 | About 16 mm past and 28 mm before the waist |
| Trailing split | 10 degrees | Default of the brief |
| Recess | a smooth trough over the middle 80 of 120 degrees, as wide as the rotor | Its volume is fixed by the compression. The true shape is narrower and deeper |
| Side and corner seals | 0.3 of an apex seal per chamber, to the case | Smaller path, as the brief says |
| Hot side of the housing | from 65 to 270 degrees along it | Trailing plug to the lower waist: combustion, expansion, exhaust |
| Intake stages, High Power | second port 3,500, third 6,500 rpm | The text of [3]. The figure in the same paper shows 3,750 and 6,000. The steps at 5,500 and 7,500 belong to an air inlet and the tuning valve |
| Second port, Standard Power | 3,500 rpm | As High Power. [3] gives none for it |
| Mixture, fuel | 12.8:1, 95 RON | As the piston engines |

### Other rotary presets (R4)

I found no published port areas or timings for bridge or peripheral intakes, so these are **estimates**. No target is set for these engines, and nothing was fitted to them.

| Preset | Ports | Other |
|---|---|---|
| 1 rotor | Renesis Standard Power's | redline 8,000 rpm |
| 2 rotors, bridge | 13B-REW side ports, plus a bridge of 3.5 cm² per secondary port, open from 90 degrees before top centre to 20 after bottom | peripheral exhaust 9.5 cm², idle 1,200, redline 9,000 rpm |
| 2 rotors, peripheral; 4 rotors | intake 16 cm², 86 before top to 75 after bottom; exhaust 13 cm², 73 before bottom to 65 after top | a butterfly per runner, idle 1,500, redline 9,000 rpm |
| 3 rotors | 13B-REW side ports and peripheral exhaust | 9.4:1, redline 8,000 rpm |

### Constants that may be fitted, and their ranges

One set for all rotaries, fitted to the High Power engine only. The six piston constants stay frozen.

| Constant | Allowed | Reason |
|---|---|---|
| Leakage per apex seal | 0.5 to 2 mm² | The brief. NASA used 1.7 and calls it probably high |
| Wall heat multiplier | 1.0 to 2.0 | The pistons have 1.5 |
| Slot turbulence multiplier | 0.5 to 2 | On the turbulence made by the flow along the slot |
| Friction A | 0.1 to 0.5 bar | The pistons have 0.20 |
| Friction C | 0.04 to 0.12 bar s/m | The pistons have 0.094. A rotary has no valve train or skirts, but oil and side seals |

### High Power runs, and what changed after seeing them

The estimates and ranges above were committed first (ad8a879). These two model changes came later, after High Power results and before any Standard Power run. No range and no pipe length was changed.

| Step | 5500 rpm | 8500 rpm |
|---|---|---|
| First run, starting constants | 96 N m | 103 hp |
| Turbulence of the slot by the pistons' law | 114 N m | 141 hp |
| A runner for every intake port | 129 N m | 133 hp |
| Best corner of the ranges, before both changes | 159 N m | 195 hp |
| Best corner, after both | 190 N m | 217 hp |

- **Turbulence.** At first the slot made turbulence by wall friction with a skin factor of 0.008. The burn took 109 degrees (10 to 90%) and u' was 0.67 rotor surface speeds, against 2.2 mean piston speeds in the K20A2. In this model u' is a scale of entrainment, set by the law of Poulos and Heywood. So the flow along the slot now goes through that same law and its fixed factor. The burn takes 61 degrees.
- **Runners.** One pipe as wide as all three ports was a shortcut noted above. It is too wide while a port is shut. Now each port has its own.
- **A fault:** near 180 degrees after top centre a chamber touches only the hot half of the housing. The crevices divided by the area of the other half, which was zero. They now follow the flank.

**Fit**, 34 runs on High Power, scored on the larger miss of peak power and peak torque:

| Constant | Frozen value | Allowed |
|---|---|---|
| Leakage per apex seal | 0.5 mm² | 0.5 to 2 |
| Wall heat | 1.0 | 1.0 to 2.0 |
| Slot turbulence | 2.0 | 0.5 to 2 |
| Friction A | 0.1 bar | 0.1 to 0.5 |
| Friction C | 0.04 bar s/m | 0.04 to 0.12 |

220 hp at 9000 rpm and 192 N m at 6000 rpm: power 7% low, torque 11% low. **All five constants sit on the edge of their range**, which says that the model loses something it should not. The likely place is wall heat: even at 1.0 the rotor takes 8% of the fuel's energy, and NASA's model, fitted to measured pressures of a leaner engine, has 4.5% (ref. 6 of ROTARY.md).

**Not used:** a longer runner. With 700 mm the torque at 5500 rpm would be 221.5 N m, on target, but no source gives that length. The heat range was not widened either.

## Standard Power runs

Every run for power or torque, in order.

1. Commit ddfc198, constants as frozen: **197.0 hp at 8000 rpm, 142.9 lb-ft at 6000 rpm.** Targets 197 hp at 7200 and 164 lb-ft at 5000. Every check passes. Torque is 13% low, close to its limit of 15%, and both peaks come 800 to 1,000 rpm late.
2. Same commit, power only, 7750 to 9000 rpm: is 8000 a true peak or only the end of the test's sweep? It is one: 196.4, 197.0, 196.4, 193.4, 188.6, 181.9 hp.
3. The R3 test again after stage R4's changes to the live engine: the same numbers. From here on `check.sh` runs this test each time. A run is logged here only if a number changes.

That power agrees to the last digit is luck: High Power, with the same constants, is 7% low.

## Turbo (stage 9)

No constant was fitted. Every size is an estimate made before the first run: see "Turbo sizes" in DECISIONS.md.

**Mazda 13B-REW**, `data/engines/rew13b.json`. From ROTARY.md: 9.0:1, port timings and intake port areas. Estimates, with reasons:

| | Value | Why |
|---|---|---|
| Boost | 0.75 bar | 10 to 12 psi by an owner's notes (ref. 8) |
| Exhaust port | 9.5 cm² | Mazda says the Renesis port is about twice the old one, and that one is taken as 19 |
| Header | 200 mm | short turbo manifold |
| Air to fuel | 11.5 | rich, as boosted rotaries run |
| Speed limit | 8000 rpm | where the red zone of the car begins |
| Turbos | one single | the car has two in sequence; not modelled |

First run, blind: **265.9 hp at 6,500 rpm** against 255 published, **222.7 lb-ft at 5,000** against 217. Its own peaks are 271.0 hp at 7,000 and 230.1 lb-ft at 5,500. That is 4% and 3% high, closer than the engines without a turbo, and says little about the model: boost sets most of it, and boost is a guess. Report only, as ROTARY.md asks.
