# Blocked

Two tests fail. Both are left failing, with their limits unchanged.

## 1. Stage 6: F20C blind, peak power

**198.2 hp against a lower limit of 204 (240 less 15%).** Misses by 2.8%. Peak speed (8250 rpm), peak torque (141.6 lb-ft), efficiency and exhaust temperature pass.

| Run | What changed in the physics, with the K20A2 fitted again each time | F20C power |
|---|---|---|
| 1 | Exact outflow at pipe ends (it was 21 to 24% low above a pressure ratio of 1.6), crevices, entry losses | 201.2 hp |
| 2 | Collectors keep the gas's momentum (Borda-Carnot within 0.004), end corrections at every open mouth, a solver fault fixed | 200.3 hp |
| 3 | The throttle is fed by the moving air in the duct (it passed 19.7% too little, now 0.3%) | 198.2 hp |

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

**Best explanation.** The header does what it should, but the peak belongs to the intake. In the test's engine the longer header raises mean torque from 2500 to 4500 rpm by 5.3% and lowers it from 7000 to 9000 rpm by 2.3%. The 330 mm runner puts a strong peak at 5850 rpm, and the header isn't strong enough to move it. With a 200 mm runner instead, the peak goes 5047, 3783, 3097, 2500 rpm for 400, 650, 900 and 1200 mm.

The brief doesn't name an engine for this test. I chose a plain 86 × 86 mm inline-4 before I knew the result. The K20A2 or a short runner would make the test pass, but picking the engine by the result would be bending the test, so it stays. **If you'd rather have the K20A2 as the test engine, that is your call to make.**
