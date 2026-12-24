# Blocked

Three tests fail. All are left failing, with their limits unchanged.

## 1. Stage 6: F20C blind, peak power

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

## 2. Stage 5: a longer header moves the torque peak to lower rpm

**Header 400 to 900 mm moves the peak by +18 rpm, from 5951 to 5968. The test wants at least 100 rpm lower.** The same test for the intake runner passes, by 636 rpm.

1. It passed at first, but only because of the false outflow at pipe ends (run 1 above). With exact outflow it failed: +12 to +78 rpm over several sets of constants.
2. Collector momentum and end corrections: +23 rpm.
3. Throttle fix and new constants: +18 rpm.
4. Finer steps (250 instead of 500 rpm) and more lengths: 5825 rpm at 400 mm, then 5875, 5850, 5843 and 4875 rpm at 650, 900, 1200 and 1500 mm.
5. Other engines, 400 to 900 mm: K20A2 6847 to 6099 (as the test wants), flat-4 5831 to 3197 (as the test wants), single stays at 2500, the lowest speed run; inline-6 5191 to 5769, V8 4813 to 5666, V12 5770 to 5899 (the wrong way).

6. Other physics, same test: header friction and heat down 30%, collector volume × 0.3 and × 2, runner friction × 2, intake flow × 1.09: +13 to +23 rpm. Exhaust flow shaped like the one K20A2 bench table: -164 rpm, which would pass, but four other measurements contradict that table's low-lift values (0.62 of the law against 0.93 to 1.18), so it is not used.

**Best explanation.** The header does what it should, but the peak belongs to the intake. In the test's engine the longer header raises mean torque from 2500 to 4500 rpm by 5.3% and lowers it from 7000 to 9000 rpm by 2.3%. The 330 mm runner puts a strong peak at 5850 rpm, and the header isn't strong enough to move it. With a 200 mm runner instead, the peak goes 5047, 3783, 3097, 2500 rpm for 400, 650, 900 and 1200 mm.

**Decision: the test keeps its engine and stays failing.** The brief doesn't name one. I chose a plain 86 × 86 mm inline-4 before I knew the result. The K20A2, or the same engine with a short runner, would pass, but choosing the engine by the result would be bending the test. Nothing is left open here.

## 3. Stage 7: half orders of a cross-plane V8 over a flat-plane V8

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

**Best explanation.** Two things, both about 5 to 10%:
- Too much heat goes to the walls: 18 to 22% of the fuel's energy. The rotor takes 8%, where NASA's fitted model has 4.5%.
- The intake runner's length is a guess of 420 mm. At 700 mm the model gives 163 lb-ft at 5500 rpm.

Neither was used. A lower heat range or a longer runner would pass the test, but only by picking the answer. Mazda's drawing of the intake, or a measured heat balance of a 13B, would settle it.

