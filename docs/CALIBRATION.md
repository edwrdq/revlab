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

