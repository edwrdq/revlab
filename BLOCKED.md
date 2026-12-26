# Blocked

After Honda's measured flow and friction (December 2026, `docs/BREATHING_DATA.md`, F to J) these fail, with limits unchanged: 2 to 5, 7 to 12 and the new 14. **Now passing: 1, the F20C's power; 13, the knock margin in hot air; and of 8 the K20A2's power and its speed.** Number 6 passes too. Text below that names other values for a number is from before; the first line of each has today's.

## 1. Stage 6: F20C blind, peak power

**Passes since December 2026: 209.7 hp at 8000 rpm, limit 204.** The solver's high-lift valve flow was up to 14% too low and its friction too high. Both now follow what Honda measured, fitted to those curves only; no constant was fitted to power. What is left of the gap to 240 is ranked in `docs/BREATHING_DATA.md`, J. What follows was written when it failed.

**198.2 hp against a lower limit of 204 (240 less 15%).** Misses by 2.8%. Peak speed (8250 rpm), peak torque (141.6 lb-ft), efficiency and exhaust temperature pass.

| Run | What changed in the physics, with the K20A2 fitted again each time | F20C power |
|---|---|---|
| 1 | Exact outflow at pipe ends (it was 21 to 24% low above a pressure ratio of 1.6), crevices, entry losses | 201.2 hp |
| 2 | Collectors keep the gas's momentum (Borda-Carnot within 0.004), end corrections at every open mouth, a solver fault fixed | 200.3 hp |
| 3 | The throttle is fed by the moving air in the duct (it passed 19.7% too little, now 0.3%) | 198.2 hp |

A fourth attempt, separate valve flow for intake and exhaust, was stopped before any F20C run. It rests on one flow bench table that four other measurements contradict. See "Attempt 4" in `docs/CALIBRATION.md`.

Checked and ruled out, on the K20A2: heat transfer in the intake (already 1.7 times the smooth pipe law), knock (the model knocks too late, but that touches 2000 rpm only), grid (under 0.5% from 12 to 2.5 mm), valve flow (below). Details in `docs/CALIBRATION.md`.

**Best explanation.** The F20C follows the K20A2 at 1.05 times its power; the real ratio is 1.20. Two things hold the model down:
- The K20A2 is itself 6% low (188.5 of 200 hp). Its power is flat within 0.5% from 7500 to 8250 rpm, where the real one falls after 7400. To keep its peak below 7900 rpm the fit needs high friction and low valve flow. Measured heads flow about 10% more than the fit's value. With the measured flow the K20A2 reaches 200 hp but peaks at 8000 to 8500 rpm.
- The F20C's cams, exhaust valve, runner, throttle and header sizes are estimates, taken over from the K20A2 with small steps. A real F20C at 240 hp probably breathes better than that. These were fixed before run 1 and are not changed.

A measured F20C cam card and manifold drawings would settle the second point.

**They were found (`docs/BREATHING_DATA.md`), and they settle it: the F20C's inputs are not the reason.** With owners' cam cards, Honda's own manifold drawing and volume, and a measured pipe it makes **195.7 hp at 8000 rpm**, 1.3% less than with the estimates. It now misses by 4.1%. Honda's paper points at the solver instead: its valve flow is 12 to 14% below what Honda measured at high lift, and its friction 9 to 22% above. With both as measured the F20C makes 211.8 hp and passes. Both are physics shared by all engines and would need a new fit, so they are left for a later decision.

**December 2026, three more attempts, constants as frozen** ("Breathing study" in `docs/CALIBRATION.md`):

| Attempt | F20C | Why it isn't used |
|---|---|---|
| Cam events as on K20 cam cards, 10° longer at 1 mm lift | 197.6 hp | no gain, and the lift at which Honda states its duration is unknown |
| Intake valve flow × 1.09, as measured heads show | 204.3 hp, passes by 0.1% | takes the K20A2 out of its own speed limits |
| All of the fuel's evaporation heat taken from the air | 206.0 hp, passes | contradicts the measured gain of direct over port injection |

## 2. Stage 5: a longer header moves the torque peak to lower rpm

**Now +15 rpm, from 5931 to 5947; it was +18.** A test of the header's own boost is number 14.

**Header 400 to 900 mm moves the peak by +18 rpm, from 5951 to 5968. The test wants at least 100 rpm lower.** The same test for the intake runner passes, by 636 rpm.

1. It passed at first, but only because of the false outflow at pipe ends (run 1 above). With exact outflow it failed: +12 to +78 rpm over several sets of constants.
2. Collector momentum and end corrections: +23 rpm.
3. Throttle fix and new constants: +18 rpm.
4. Finer steps (250 instead of 500 rpm) and more lengths: 5825 rpm at 400 mm, then 5875, 5850, 5843 and 4875 rpm at 650, 900, 1200 and 1500 mm.
5. Other engines, 400 to 900 mm: K20A2 6847 to 6099 (as the test wants), flat-4 5831 to 3197 (as the test wants), single stays at 2500, the lowest speed run; inline-6 5191 to 5769, V8 4813 to 5666, V12 5770 to 5899 (the wrong way).

6. Other physics, same test: header friction and heat down 30%, collector volume × 0.3 and × 2, runner friction × 2, intake flow × 1.09: +13 to +23 rpm. Exhaust flow shaped like the one K20A2 bench table: -164 rpm, which would pass, but four other measurements contradict that table's low-lift values (0.62 of the law against 0.93 to 1.18), so it is not used.

**December 2026, more attempts:**

7. The wave itself. Its return to the exhaust valve is within 7.4% of a hand calculation for 600 to 1200 mm at 3000 to 6000 rpm, and each longer header clears the cylinder best at a lower speed, 5000 down to 3000 rpm. Stage 14 tests both. So the header physics is right.
8. Collector momentum none or all: +64 and +21 rpm. Open ends 0 or 1.2 radii longer: +17 and +95.
9. Cam events as on K20 cam cards: +163. Exhaust valve flow × 0.85: -28. Half the wall heat during gas exchange: +51. All evaporation heat from the air: +29. Finer grid: +15.

**Best explanation.** The header does what it should, but the peak belongs to the intake. In the test's engine the longer header raises mean torque from 2500 to 4500 rpm by 5.3% and lowers it from 7000 to 9000 rpm by 2.3%. The 330 mm runner puts a strong peak at 5850 rpm, and the header isn't strong enough to move it. With a 200 mm runner instead, the peak goes 5047, 3783, 3097, 2500 rpm for 400, 650, 900 and 1200 mm.

**December 2026, full curves** for 400 to 900 mm in steps of 50 (`docs/BREATHING_DATA.md`, part E): the peak stays on one hump, 5802 to 5887 rpm, at all eleven lengths. The header's own gain moves from 5000 down to 2750 rpm, but its hump is always the lower one. With a 200 mm runner the peak follows the header, 5043 to 3114 rpm. This confirms the explanation above.

**Decision: the test keeps its engine and stays failing.** The brief doesn't name one. I chose a plain 86 × 86 mm inline-4 before I knew the result. The K20A2, or the same engine with a short runner, would pass, but choosing the engine by the result would be bending the test. Nothing is left open here.

## 3. Stage 7: half orders of a cross-plane V8 over a flat-plane V8

Since the live engine has temperatures: 15.9 dB. The numbers below are from before.

**16.5 dB against a lower limit of 20.** It passed with 76 dB while all headers had the same length. Then the live engine got individual header lengths, as asked. In a flat-plane V8 they put 1.4% of the energy at half orders; the cross-plane V8 has 62%.

1. One source of variation at a time: header lengths alone 17.2 dB. All others alone pass: valve flow 32.1, cycles 38.5, cylinder burn 46.9, fuel 53.6, second bank's pipe 61.2 dB.
2. Is it the grid? Exhaust cells of 28, 34 and 48 mm: 16.3, 16.4 and 16.8 dB. No.
3. Is it the draw? Seeds 1 to 5: 16.4, 17.0, 17.9, 17.6 and 17.7 dB. No.
4. Is the spread of 0.3 of the port distance right? No published figure found (`docs/AUDIO.md`). With 0.15 the test would pass at 20.9 dB, with 0.45 it gives 13.3 dB. It is an estimate written before the test was run, and is not changed to pass it.

**Best explanation.** The test was written for engines with equal headers, where any limit passes. A real flat-plane V8 with unequal headers also has half orders. A measured set of header lengths would settle it.

For a short time the test passed because it ran without variation while the app ran with it. That was wrong and is undone: it now tests what the app plays.

## 4. Stage R3: peak torque of the Renesis High Power

**141.5 lb-ft (192 N m) at 5750 rpm against a lower limit of 143.1.** Target 159 at 5500. Power (220 of 238 hp), both peak speeds and every blind Standard Power check pass.

1. Constants as first written: 71 lb-ft at 5500 rpm. The best corner of the allowed ranges gave 117. Fitting alone could not do it.
2. Turbulence of the slot by the same law as in the pistons, in place of a wall friction estimate: best corner 128 lb-ft at 5500 rpm. The burn went from 109 to 61 degrees.
3. A runner for each intake port instead of one wide pipe for all: best corner 140 lb-ft at 5500 rpm.
4. Fit of all five constants inside their ranges, 34 runs: 141.5 lb-ft. All five end on the edge of their range.

**December 2026, three more attempts,** 4500 to 9000 rpm in steps of 500, 141.3 lb-ft unchanged:

1. Port flow coefficient 0.80 instead of 0.72: 143.1 lb-ft, on the limit. No measured flow of a side port was found, and 0.72 was written before any run.
2. Half the wall heat while the ports are open: 142.7. Half the extra pipe losses: 143.4. Neither has a source.
3. All of the fuel's evaporation heat from the air: 147.4, passes. It contradicts measured engines, see "Breathing study" in `docs/CALIBRATION.md`.

**Best explanation.** Two things, both about 5 to 10%:
- Too much heat goes to the walls: 18 to 22% of the fuel's energy. The rotor takes 8%, where NASA's fitted model has 4.5%.
- The intake runner's length is a guess of 420 mm. At 700 mm the model gives 163 lb-ft at 5500 rpm.

Neither was used. A lower heat range or a longer runner would pass the test, but only by picking the answer. Mazda's drawing of the intake, or a measured heat balance of a 13B, would settle it.


## 5. Stage R4: pulse rate of a single rotor at 4000 rpm

**The strongest line of the sound is 200.0 Hz, three times the 66.7 Hz of the pulses.** The other seven cases (1 rotor at 8000 rpm, 2, 3 and 4 rotors at half and full speed) are exact.

1. Other ways to find the pulse rate, for all eight cases. Loudest line: this one fails. Pitch by autocorrelation: 3 rotors at 8000 and 4 rotors at 4500 and 9000 rpm fail. Flow out of the exhaust ports: 1 rotor at 4000 (133 Hz) and 3 rotors at 4000 (400 Hz) fail. The test keeps the first and simplest.
2. How near is it? The first three harmonics are at -0.6, -2.3 and 0.0 dB. At 2000, 3000, 3500 and 5000 rpm a higher harmonic is also loudest, at 4500, 6000 and 8000 the first.
3. Is it a pipe? One length changed at a time. A header half as long, a runner half as long again or a longer muffler puts another line on top. A longer header or tail, or a shorter runner, does not. No single pipe is the cause.

**Best explanation.** The pulses do come at 66.7 Hz. A single rotor blows down sharply once per turn, and the sound far away is the change of the flow, which raises each harmonic by its number. So the first few come out about equally loud, and the test asks for the loudest. All pipe lengths of this engine are estimates. None was changed to pass.

## 6. Stage 7: throttle to sound of the 4-rotor

**Now 48.4 ms, so it passes. It was 66.0 ms against a limit of 50 up to ebc2838.** Nothing was changed for it: the walls and pipes of the live engine now have other temperatures at idle, so the four openings find other charges. As point 3 shows, a late first fire can come back with any change.

What follows was written when it failed. The V12 (30.2) and the Renesis (49.9) pass. The 4-rotor has peripheral ports, idles unevenly on residual gas, and is caught at 800 to 1,100 rpm. The test takes the slowest of four openings: 43 ms in the engine, 23 in the buffers.

1. Shorter buffers, 37 to 23 ms in all. They now keep 5 ms in hand for the V12 on a busy computer. Even with none the engine alone would use 43 of the 50.
2. Eight other openings: 15 to 27 ms in the engine, 38 to 50 with buffers. So most are inside the limit, and a few are not.
3. One change at a time, eight openings each, slowest in the engine: idle set to 1800, 2000, 2500 rpm: 22, 25, 24 ms. Twice the inertia 42, runners half as long 24, side ports 25. None makes it certain: now and then the first fresh charge does not burn, and the sound changes one chamber later.

**Best explanation.** It is the engine, not the sound path. The idle speed stays at 1,500 rpm: a tuning course gives about that for heavily ported 13Bs (https://www.hpacademy.com/courses/practical-standalone-tuning/adaptronic-step-6-idle-tuning/). Changing it, or the four moments the test picks, would pass by choosing the answer.

## 7. Stage 13: the two Renesis versions sound alike

Since the live engine has temperatures: 0.76 dB. The numbers below are from before.

**0.93 dB apart against a limit of 2.** The test compares every pair of presets in third octaves, at idle and at 4,000 rpm, full throttle. The next closest pair, inline-6 and V12, is 2.99 dB apart. All others are above 4.7.

1. Another speed, same measure: 0.85, 0.53, 0.66, 1.34, 1.24, 0.98 and 2.20 dB at 2000 to 8000 rpm in steps of 1000.
2. A finer measure, harmonic by harmonic (60 of them): 1.02, 0.62, 1.09, 1.40, 1.18, 0.95 and 2.56 dB at the same speeds.
3. Two copies of the same High Power engine, with other small differences between chambers and cycles: 0.93 dB at idle, 0.81 at 4,000 rpm. So up to there the two versions differ no more than two cars of one version.
4. Each at its own redline, 9,000 and 7,500 rpm: 10.4 dB.

**Best explanation.** The result is right and the test asks for too much here. The two share rotor, housings, exhaust and pipes. They differ in port timings by a few degrees, and in a third pair of ports that opens at 6,500 rpm. The limit was set before the first run and stays. The brief's own six presets (single, inline-4, inline-6, flat-4, V8, V12) pass.

## 8. Stage 6: the K20A2 with sourced data

**Now 187.7 hp at 7500 rpm, both pass. The torque peak still fails: 137.6 lb-ft at 2750 rpm, limit 5100 to 6900.** The high cam's hump is 136.9 at 7000, 0.7 lower. One group undone at a time: the 48 mm pipe, unverified, holds that hump down by 9 lb-ft, the new cams by 3. With either undone the high cam's hump is the higher one, but at 7000 rpm with the 54 mm pipe, still outside the limit; with the old cams at 6750, inside. The cams are the maker's and now shown to be the American ones, so undoing them is no answer. The speed of that hump depends on runner and header lengths and cam timing, all estimates.

Before the measured laws: **177.9 hp (at least 180), power peak at 8000 rpm (at most 7900), torque peak at 2750 rpm (5100 to 6900).** It passed all three with the old estimates: 188.5 hp at 7750 and 136.5 lb-ft at 6750. Peak torque, 136.5 lb-ft, and efficiency still pass. Every step is in `docs/BREATHING_DATA.md`.

- **Power:** cams and ports from the FIA's form change it by 0.2 hp together. The exhaust pipe of 48 mm, as two owners give it, takes 10 hp.
- **Speed of peak power:** the curve is flat near its top, and the new cams are open longer. With them alone it is already 8000.
- **Speed of peak torque:** the curve has two humps. With the old data the low cam's, 136.2 lb-ft at 2750, was just under the high cam's, 136.5 at 6750. The new cams turn that round, 137.3 against 134.8. The pipe then takes the high cam's hump down to 126.7 at 7000.

**Best explanation.** The solver's constants were fitted to the old K20A2, partly guessed, so its good marks were partly the fit's. Now that the data is better the fit is off. Two things would settle it, and neither was part of this work: a new fit, with the valve flow and friction Honda measured, and a caliper on a stock 2002 RSX Type S pipe.

## 9. Stage 8: changing cams at 3,000 instead of 5,800 rpm

**Now 0.9%, further from the limit.** At 4000 rpm the high cam gains little over the low one, 0.954 against 0.945 filling. Probably because the low cam gains more from the better valve flow. With the old laws the difference is 1.7%, with a 54 mm pipe 2.3%, with the old cams 5.6%. It is the maker's cam and the unverified pipe together, not a control that does nothing: the switch works.

Before: **the filling at 4000 rpm changes by 1.7%, the test wants 2%.** With the old data it was 7.7%. The test takes the K20A2 as its engine. One group of data at a time: cams 4.3%, ports 3.3%, exhaust pipe 1.7%. The control works. The high cam of the FIA's form has less lift and longer duration than the old one, which helps less at 4000 rpm, and the narrow pipe holds back the rest.

## 10. Stage 9: knock at 1.2 bar of boost

**The same now.** Boost with the pipe at 48, 51 and 54 mm: 0.77, 1.01 and 1.19 bar of the 1.2 asked for. With 54 the spark is held back by knock, as the test wants.

**The spark is not held back by knock, the test wants that it is.** The test puts a turbo on the K20A2 at 9:1. With the 48 mm pipe behind the turbine the turbo makes 0.79 bar instead of the 1.2 asked for, so the charge stays 12 K cooler and doesn't knock. With the 54 mm pipe, and the new cams and ports, it knocks as before. The other checks of boost and knock pass, among them that boost costs advance. A real car with a turbo gets a wider pipe; the test's engine would need one too, but choosing the test's engine by its result would be bending the test.

## 11. Stage 7: largest step between two samples, 30 s over 3 s

**The same now, 1.29** (0.0063 in 3 s, 0.0081 in 30 s).

**1.29, limit 1.1.** The test looks for clicks: the K20A2 at 5000 rpm, full throttle, 1.5 s after a start. There is no click. The largest step rises evenly, from 0.006 in the first 3 s to 0.008 after 20 s, over 5 to 10 samples of an ordinary pressure front, the same with five other seeds. The sound gets louder as walls and pipes warm: in 2 minutes its level rises by 33%, and with the old data by 35%. With the old data the steepest front hardly grew with it, 1.04 to 1.07. After a minute of running the ratio is 1.04 and 1.15 with two seeds. The narrow pipe also halves the level, which makes the front the larger part of the sound. The separate search for clicks in every engine still passes.

## 12. Stage 12: two parts touch at one corner of the allowed sizes

**1 pair, limit 0,** in both geometry tests. It is not the K20A2 but one of its 8 stretched copies: bore 60, stroke 110 mm, compression 14. There the drawn header touches the flywheel. The header's bore went from 37 to 38.5 mm at the port; with the old bore nothing touches. The K20A2 as it is, and the other 188 engines, are clean. It is only a picture and changes no result. The search that bends the pipes should keep clear of the flywheel at this size; that is code, and this work was to change data only.

## 13. Stage 16: knock margin lost in hot air

**Passes since the measured laws: 1.03 points, just.** With so little to spare any change of breathing can turn it again.

Before: **0.90 points lost between 15 and 45 °C, the test wants 1.** That is Solve at 5000 rpm with the spark 6° late: 52.4 to 51.5%. The live engine at 6500 rpm loses 10 points, 9 to -1%. With the old data Solve lost 4.1. Hot air is thinner as well as hotter. With the new data the peak pressure falls from 64.5 to 57.4 bar, which nearly makes up for the heat; with the old it stayed at 61. With only the new cams the margin even rises by 4.8 points. So this check hangs on where the engine's breathing stands at one speed. Torque in hot air and the spark of the turbo engine pass.

## 14. Stage 14: the header's own boost follows its length

New in December 2026, limits set from a hand calculation and committed before the first run (`docs/BREATHING_DATA.md`, I). Three checks, two fail:

| | Measured | Limit |
|---|---|---|
| Smallest step to a lower speed, 100 mm longer | 122 rpm | 125 |
| Fall from 400 to 900 mm against hand | 52% | 50%, passes |
| Worst speed against hand | 32% off | 25% |

1. The first version compared with engines of 5 and 6 m headers. They had echoes of their own, up to 21.6 N m apart. Now the mean of eight lengths, known to 1.3 N m. Results of both are written down.
2. **The boost does move down at every step:** 5008, 4454, 4124, 3867, 3745, 2809 rpm. By hand 7364, 5761, 4759, 4048, 3660, 3170.
3. From 600 mm up the two agree within about 13%. At 400 mm the hand calculation is 47% above the solver.

**Best explanation.** The direction is right. The formula takes the pulse as one sharp crest and the overlap as one moment. A 400 mm header returns its echo in 1.9 ms, while the blowdown itself still runs, so the formula is at its weakest there. The other miss is 3 rpm. Neither limit was moved.

## Seen once: speed tests on 25 December 2026

In the first full check of this work the four-cylinder took 131% of a core (limit 50) and the V12 122% of real time (limit 100). Three runs later the same evening on a quiet computer gave 33, 30, 29% and 39, 38, 39%, as before. Something else must have used the processor in those seconds; what, isn't known. That check also had the 4-rotor's throttle at 56.7 ms: the new friction law was summed in another order, which changed the last digit for rotaries and with it their uneven idle. Rotaries are now bit for bit as before, and it is 48.4 again (number 6).
