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

**Since December 2026** friction A and C no longer act on piston engines, and valve discharge acts on exhaust valves only. Honda's measured curves took their place (`BREATHING_DATA.md`, F and G). The frozen values are unchanged; they still rule engine files that say `"measured": "none"`.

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


## Breathing study (December 2026)

Question: a longer header does not lower the torque peak, the F20C makes 198 of 240 hp, and peak torque is 4 to 13% low on all four reference engines. Is there one shared fault? **None was found. No physics and no constant changed.** What follows is why.

### Waves in the header are right

`revlab-tool ports <engine.json> <rpm> [header mm]` logs the pressure at both valves against crank angle and splits it into the wave leaving the exhaust valve and the one coming back. By hand: ride down the pipe at u + c and back at c - u through the gas in it. Stage 14 repeats this.

| Header, engine of the header test | 3000 rpm: solved / by hand | 5000 rpm | 6000 rpm |
|---|---|---|---|
| 400 mm | 1.16 / 1.52 ms | 2.25 / 2.26 | 2.26 / 2.26 |
| 600 mm | 2.35 / 2.47 | 3.17 / 2.95 | 3.26 / 3.18 |
| 900 mm | 3.60 / 3.71 | 4.10 / 4.21 | 4.80 / 4.58 |
| 1200 mm | 4.87 / 4.89 | 5.61 / 5.54 | 5.62 / 5.44 |

At 400 mm and 3000 rpm the suction returns into the crest that is still leaving. The formula 2L/c with still gas gives 1.1 to 4.0 ms, up to half of the true time, since the gas moves at up to half the speed of sound.

The header also tunes where it should. The speed with the least burned gas left behind is 5000, 4500, 4000, 3500 and 3000 rpm for 400, 500, 600, 750 and 900 mm. At 6000 rpm the 900 mm header has its next tuned speed: residual gas falls from 3.1 to 1.7% and filling rises from 1.059 to 1.088. That is where this engine's 330 mm runner peaks already, so the peak stays.

The intake was held against a published curve: Honda's Fig. 16 for the K20A gives best filling at about 5600, 5100, 4500, 4100 and 3700 rpm for runners of 300 to 700 mm (https://global.honda/en/technical-review/PDF/012-2/012-2_45e.pdf, read off the figure). The header test's engine with cam 0 and a 100 mm port added gives 5000, 5250, 4750, 4250 and 3750, on a 250 rpm grid.

### One suspect at a time

Constants as frozen. Header: change of the torque peak from 400 to 900 mm; the test wants -100 or lower.

| Change | Header | K20A2 torque | K20A2 power |
|---|---|---|---|
| none | +17 rpm | 136.5 lb-ft at 6835 | 188.5 hp at 7750 |
| exhaust pipe friction × 0.5 / intake × 0.5 | +23 / +16 | | 190.6 at 8250 / 189.8 at 8000 |
| exhaust pipe heat × 0.5 / intake heat 0 | +18 / +43 | - / 140.3 | 187.9 / 192.5 at 8250 |
| all extra loss heads × 0.5 | +15 | 140.0 | 194.0 at 8000 |
| collector volume × 0.3 | +22 | | 187.5 |
| collector passes on no momentum / all of it | +64 / +21 | 131.3 / 136.5 | 180.3 at 7500 / 188.9 at 8000 |
| open end 0 / 1.2 radii longer, instead of 0.6 | +17 / +95 | 138.5 at 6076 / 139.1 at 6735 | 189.3 at 7750 / 188.1 at 8000 |
| exhaust valve flow × 0.85 / × 1.15 | -28 / +45 | | 183.3 at 7500 / 192.0 at 8250 |
| intake valve flow × 0.9 / × 1.12 | +766 / +3 | 133.0 / 141.4 at 6944 | 181.2 at 8000 / 195.0 at 8250 |
| wall heat during gas exchange × 0.5 | +51 | 139.2 | 192.3 at 8000 |
| fuel takes none / all of its heat from the air (now half) | +15 / +29 | 131.0 / 142.3 at 6793 | 182.7 / 194.6 at 7750 |
| pipe cells of 6 and 7 mm | +15 | 136.1 at 6795 | 188.0 at 8000 |
| intake cam 10° / 20° earlier, valve flow 1.08 | +738 / +710 | 140.8 / 136.3 | 191.9 at 7500 / 184.4 at 7250 |
| cam events as on cam cards (below) | +163 | 134.1 at 6988 | 188.2 at 8000 |

**Cam events.** The one place where the shared physics may be off. The model's lift law has a 278° lobe open for 229° at 1 mm. Cam cards for the K20 say duration is given at 0.10 mm and is 0.86 of that at 1 mm, or 239° (298 and 258°, 294 and 246°: https://kelfordcams.com/product/honda-k-series-camshaft; 316 and 274°, 312 and 270°: a dealer's listing of the 179-C). A law with powers 2, 5 and 8 and its duration at 0.10 mm matches both numbers. It gains nothing and moves both K20A2 peaks away from the real ones, out of their limits. It isn't used: those are aftermarket cams, and no source says at which lift Honda's 278° is meant. **An open point, not a proven fault.**

**Fuel.** With all of the evaporation heat taken from the air all three failing numbers but the header's would pass (K20A2 194.6 hp and 142.3 lb-ft, F20C 206.0 hp, Renesis High Power 147.4 lb-ft). It is the only change that lifts all engines, and it is wrong. From none to all the K20A2's torque grows 8.6%. Engines measured with both systems fill up to 9% better with direct injection, which takes nearly all of the heat from the air, than with port injection (SAE 2002-01-0839, read as a search result). So port injection can't be near "all". Half stays.

### So why are they low?

Three different reasons, not one:
- **K20A2:** it breathes enough, 1.09 at 7500 rpm. Its friction, 3.1 bar there, is high because the fit used it to hold the power peak below 7900 rpm.
- **F20C:** follows the K20A2 at 1.05 times its power. Its cams, runner and header are estimates and stay as they are.
- **Renesis, both:** fill to about 1.0. They lose 18 to 22% of the fuel's heat to the walls and burn slowly, about 48° from 10 to 90%.

### Recalibration

None. Nothing in the physics changed, and earlier fits had already searched the ranges.

### Runs of the blind engines in this study

Constants and estimates as frozen in all of them.

5. **F20C,** commit ebc2838, 2500 to 9000 rpm in steps of 500: 198.0 hp at 8000, 139.5 lb-ft at 6500.
6. **F20C,** port pressure logged at 6750 rpm (185.7 N m, filling 1.064) and 8250 rpm (171.1 N m, 1.080).
7. **F20C,** 5500 to 9500 in steps of 250, unchanged: 198.2 hp at 8250, 141.6 lb-ft at 6298 (parabola through the points).
8. **F20C,** cam events as on cam cards: 197.6 hp at 8250, 135.8 lb-ft.
9. **F20C,** intake valve flow × 1.09, the level most measured heads show: 204.3 hp at 8000, 143.7 lb-ft. This would pass by 0.1%, but takes the K20A2 out of its speed limits.
10. **F20C,** all evaporation heat from the air: 206.0 hp at 8000, 148.0 lb-ft.
11. **Renesis Standard Power,** commit ebc2838, 2500 to 9000 in steps of 500: 197.0 hp at 8000, 142.9 lb-ft at 6000.
12. Both in the full test suite at ebc2838: 198.2 hp and 141.6 lb-ft; 197.0 hp and 142.9 lb-ft.

And in the work on temperature and driving (stages 16 and 17), again unchanged and only to see that nothing moved:

13. **Both,** Solve from 2000 rpm in steps of 250, kept as the reference in `data/reference/dyno_phase_a.txt`: F20C 198.2 hp at 8250, 141.6 lb-ft at 6250. Standard Power 193.6 hp and 142.9 lb-ft at 6000, up to its redline of 7500 only.
14. **Both,** live engine, five speeds each, before (`data/reference/live_phase_a.txt`) and after the heat masses, throttle open and warm: F20C 0.04 to -0.50%, Standard Power -0.36 to -0.55%.
15. **Both,** in the tests of stage 16: Solve at 3000, 6000 and 7500 rpm and live at redline, at every run of that stage; with `--long` at all of those speeds.

In the study of real engine data (`docs/BREATHING_DATA.md`), December 2026, constants as frozen unless it says otherwise:

16. **F20C,** one input at a time through ranges written down before, 59 runs at 8300 rpm only: 191 to 202 hp, unchanged 197.8. The list is part B of the study.
17. **F20C,** 2000 to 9500 in steps of 250, sourced data added in three steps: unchanged 198.2 hp at 8250 and 141.6 lb-ft at 6250; cams 197.8 at 8000 and 144.9; runner and plenum 197.1 and 143.6; exhaust pipe **195.7 hp at 8000, 141.6 lb-ft at 6250.** This is the F20C from here on. The values were committed (c6bfeeb) before the runs.
18. **F20C,** new data, what-ifs outside the repository: valve flow × 1.13 as Honda measured 207.0 hp and 144.6 lb-ft; friction C 0.082, Honda's friction at 8000 rpm, 200.5 and 144.1; both 211.8 and 147.0. Not adopted: they are changes of the physics.
19. **Standard Power,** unchanged, 2000 to 8500 in steps of 250: 197.0 hp at 8000, 142.9 lb-ft at 6000.
20. **F20C,** new data, header 400 to 900 mm in steps of 50, 2000 to 9500 in steps of 125: `data/header_sweep/f20c.csv`.
21. d3cda3e's physics, measured intake flow and friction, committed at c4756eb before any run: **F20C 209.7 hp at 8000, 150.0 lb-ft at 6250.** Standard Power unchanged, 197.0 and 142.9.
22. F20C, flow undone: 200.5 hp, 146.5 lb-ft. Friction undone: 205.0, 145.1. Both: 195.7, 141.6.
23. F20C, 15 single changes for ranking, none used: table in `BREATHING_DATA.md`, J.
24. Stages 6 and R3 of `check.sh`: the same numbers as 21.

Renesis High Power, unchanged and with one change each, 4500 to 9000 in steps of 500: 141.3 lb-ft, 220.3 hp unchanged; port flow 0.80 instead of 0.72: 143.1, 226.9; 0.64: 138.5, 210.3; all evaporation heat from the air: 147.4, 227.3; half the wall heat during gas exchange: 142.7, 218.2; half the extra loss heads: 143.4, 229.1; half the runner friction: 142.1, 223.9.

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
