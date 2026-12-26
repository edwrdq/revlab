# Progress

Read this first, then `git log`.

## Run
```
npm --prefix ui ci && npm --prefix ui run build
cargo build --release --manifest-path src-tauri/Cargo.toml     # needs CMake: on PATH, or its path in $CMAKE
./src-tauri/target/release/revlab
```
On this computer CMake is in `.toolchain/cmake/bin/cmake`. `./check.sh 0` finds it by itself and builds everything too.

In the window: choose an engine under **Example engines**, press **Sound off** to turn the sound on, hold **Hold to rev** or the space bar. Throttle, load and cooling are under the picture, with the gauges. `PULL` in the command line runs a full pull, `HOLD,6000` holds a speed, `THROTTLE,30` a part throttle. **Solve** gives the curves and fields. **Solid model** shows the engine. `HELP` lists everything. More in `README.md`.

## Listen to files
Not in git. In `sounds/` on this computer:

| | Files |
|---|---|
| V8 before | `sounds/before/v8-{idle,mid,redline,lift}.wav`, on a busy computer `sounds/before-busy/v8-*.wav` |
| V8 after | `sounds/after/v8-{idle,mid,redline,lift}.wav` |
| V12 before | `sounds/before/v12-{idle,mid,redline,lift}.wav`, on a busy computer `sounds/before-busy/v12-*.wav` |
| V12 after | `sounds/after/v12-{idle,mid,redline,lift}.wav` |
| Other piston engines | the same folders: `k20a2`, `f20c`, `single`, `inline6`, `flat4` |
| Rotaries | `sounds/rotary/<engine>-{idle,slow,pull,lift}.wav` for `renesis_hp`, `renesis_std`, `rew13b`, `rotor1`, `rotor2_bridge`, `rotor2_peripheral`, `rotor3`, `rotor4` |

The three port types on two rotors are `renesis_std` (side), `rotor2_bridge` and `rotor2_peripheral`. All "after" and rotary files are from 2026-12-24, after part 2.

Make them again: `node tests/app/record.mjs sounds/after v8 v12` through the window, or `./build/revlab-tool wav data/engines/<engine>.json <idle|rev|slow|limiter|pull|lift> <out.wav>`. The ones from before need commit `5c62fa1`.

## Now
All stages are built: part 1 (0 to 7), rotary (R0 to R4), part 2 (8 to 13) and the improvement run of December 2026 (14 to 17). After that the estimates of the two Hondas were replaced with sourced data (`docs/BREATHING_DATA.md`). Then valve flow and friction of the piston engines were replaced by Honda's measured curves (same file, F to J). **Eleven things fail** and are left failing, with what was tried in `BLOCKED.md`:

| Stage | Measured | Limit |
|---|---|---|
| 5: longer header lowers the torque peak | up by 15 rpm | down by 100 |
| 6: K20A2, speed of peak torque | 2750 rpm | 5100 to 6900 |
| 7: cross-plane over flat-plane V8, half orders | 15.9 dB | 20 |
| 7: largest sample step, 30 s over 3 s, no click found | 1.29 | 1.1 |
| R3: Renesis High Power, torque | 141.5 lb-ft | 143.1 |
| R4: pulse rate, 1 rotor at 4,000 rpm | third harmonic loudest | first |
| 8: changing cams at 3,000 rpm changes the filling at 4,000 | 0.9% | 2% |
| 9: a turbo K20A2 at 1.2 bar knocks | no | yes |
| 12: parts that touch, a K20A2 stretched to 60 × 110 mm | 1 | 0 |
| 13: the two Renesis versions sound different | 0.76 dB | 2 |
| 14, new: the header's own boost, smallest step and speed against hand | 122 rpm, 32% off | 125, 25% |

### Measured flow and friction, December 2026

Fitted to Honda's flow and friction curves only. No constant or input was fitted to power.

| Engine | Power before | Power now | Target | Torque before | Torque now | Target |
|---|---|---|---|---|---|---|
| K20A2 | 177.9 hp at 8000 | 187.7 at 7500 | 200 at 7400 | 136.5 lb-ft at 2750 | 137.6 at 2750 | 142 at 6000 |
| F20C | 195.7 at 8000 | 209.7 at 8000 | 240 at 8300 | 141.6 at 6250 | 150.0 at 6250 | 153 at 7500 |
| Renesis High Power | 220.3 at 8750 | same | 238 at 8500 | 141.5 at 5750 | same | 159 at 5500 |
| Renesis Standard | 197.0 at 8000 | same | 197 at 7200 | 142.9 at 6000 | same | 164 at 5000 |

The K20A2's exhaust bore is unverified: 44 to 54 mm gives 174 to 199 hp. What would help most: a caliper on a stock 2002 RSX Type S pipe, and a measured heat balance.

The seventh of the old list, throttle to sound of the 4-rotor, went from 66.0 to 48.4 ms (limit 50) without anything being done for it (`BLOCKED.md`, 6).

### Real engine data, December 2026

Sources first, values committed before any run, kept whatever they gave. Best sources: Honda's paper on the F20C and the FIA's form of the Civic Type R.

| Engine | Power before | Power now | Target | Torque before | Torque now | Target |
|---|---|---|---|---|---|---|
| K20A2 | 188.5 hp at 7750 | 177.9 at 8000 | 200 at 7400 | 136.5 lb-ft at 6750 | 136.5 at 2750 | 142 at 6000 |
| F20C | 198.2 at 8250 | 195.7 at 8000 | 240 at 8300 | 141.6 at 6250 | 141.6 at 6250 | 153 at 7500 |
| Renesis High Power, Standard | | unchanged | | | unchanged | |

- **The data was not what held the F20C back.** Valve flow and friction were, and both are now as Honda measured them (above).
- **The header test** reads the intake's hump at every length. The header's own hump moves down from 5000 to 2750 rpm, as it should.

### Improvement run, December 2026

| Phase | State |
|---|---|
| A, breathing | Studied, every suspect isolated, **no shared fault found and no physics changed** (`docs/CALIBRATION.md`). The two breathing failures and the Renesis torque stay. Header length stays "unvalidated" |
| B, sound | Traced from burn to speaker, nothing faked found (`docs/AUDIO.md`, 3). Stage 15 proves it |
| C, temperature | Live heat masses, cooling circuit, cold oil, overheating (`docs/TEMPERATURE.md`). Stage 16 |
| D, driving | Gauges, throttle and load, cooling panel, reason line. Stage 17 |

Power and torque of the four reference engines, before (ebc2838) and after. They are the same, because phase A changed nothing and Solve doesn't use the live temperatures:

| Engine | Power before | Power after | Target | Torque before | Torque after | Target |
|---|---|---|---|---|---|---|
| K20A2 | 188.5 hp at 7750 | 188.5 at 7750 | 200 at 7400 | 136.5 lb-ft at 6750 | 136.5 at 6750 | 142 at 6000 |
| F20C, blind | 198.2 at 8250 | 198.2 at 8250 | 240 at 8300 | 141.6 at 6250 | 141.6 at 6250 | 153 at 7500 |
| Renesis High Power | 220.3 at 8750 | 220.3 at 8750 | 238 at 8500 | 141.5 at 5750 | 141.5 at 5750 | 159 at 5500 |
| Renesis Standard, blind | 197.0 at 8000 | 197.0 at 8000 | 197 at 7200 | 142.9 at 6000 | 142.9 at 6000 | 164 at 5000 |

`./check.sh` takes about 25 minutes, more than the 5 the brief asks for. `./check.sh <stage>` is the quick way. The long tests need a quiet computer: with others busy, the K20A2 has had underruns once (23 in 10 minutes). The V12's load went over its 60% twice (61.1 and 60.5%). Since then the two gas threads no longer slow each other down, which took the V12 from 48.7 to 40.7% in the short test (`docs/AUDIO.md`).

## Measured
Machine: i7-13620H, 16 threads, 32 GB, NVIDIA RTX 4070 Mobile and Intel UHD, KDE Plasma on Wayland, WebKitGTK 2.54.4.

### Stage 0
- Viewport 720 × 540, 3,528 quads: 59.5 fps (limit 30). Request and transfer 2.5 ms, expand and draw 0.4 ms. The machine has a GPU, but the frame is drawn on the CPU.
- Sound: PulseAudio, real device, 60 s with 0 underruns while the window was resized 38 times.

### Stage 1
- Species cp, h, s: worst 0.0004%. Equilibrium: worst 0.005 K, mole fractions 0.0005%, atoms 2e-14. Isentropic: 0.004 K.

### Stage 2
- Ignition delay, all 54 rows: worst 0.03% (limit 5%). All 8 steps where delay grows with temperature appear.
- Thermal NO: worst 1.2% with direct radicals, 6.6% with table radicals (limit 10%).
- Ignition table, 200 random points: all within 0.94% (limit 25%, and 95% within 10%). Range 588 to 1250 K, 4 to 180 bar, phi 0.5 to 1.7, residual 0 to 0.5.

### Stage 3
- Motored compression within 0.054% of the isentrope. Energy closes to 1e-12%, mass to 4e-14.
- Best torque with half the charge burned 10.6, 7.2 and 5.6° after top centre at 2000, 4000 and 6000 rpm (limits 4 to 14), peak pressure at 12.8 to 14° for the last two.
- Burn duration grows 9.5% from 2000 to 6000 rpm (limit 40%). Fastest burn at phi 1.1.

### Stage 4
- Sod density error 0.0027 (limit 0.005). Observed order 2.35. Pipe resonance within 0.06%. Orifice within 0.16%. Network conserves mass to 3e-15.
- Strong outflow within 0.19% of the exact fan, collector loss within 0.004 of Borda-Carnot, throttle at a duct within 0.32%.
- 26 ns per cell and step.

### Stage 5
- Firing order exact for every preset and 24 made-up layouts. Cross-plane V8: gaps in a bank 180, 270, 180, 90. Flat-plane: all 180.
- Best volumetric efficiency of a plain 4-valve four: 1.06 (limits 0.8 to 1.15).
- Runner 250 to 500 mm lowers the torque peak by 636 rpm. **Header 400 to 900 mm: +15 rpm, fails.**
- Cycle to cycle 0.14% at worst (limit 0.5%). Air and fuel in against exhaust out: 0.02%.

### Stage 6
| | Measured | Target | Limits | |
|---|---|---|---|---|
| K20A2 power | 187.7 hp at 7500 rpm | 200 at 7400 | 180 to 220, 6900 to 7900 | pass |
| K20A2 torque | 137.6 lb-ft at 2750 rpm | 142 at 6000 | 127.8 to 156.2, 5100 to 6900 | passes, **fails** in speed |
| F20C power, blind | 209.7 hp at 8000 rpm | 240 at 8300 | 204 to 276, 7500 to 9100 | pass |
| F20C torque, blind | 150.0 lb-ft at 6250 rpm | 153 at 7500 | 130 to 176 | pass |

The K20A2's torque has two humps, 137.6 lb-ft at 2750 rpm on the low cams and 136.9 at 7000 on the high ones. Efficiency at full load 22 to 29%, exhaust 1100 K. A full sweep of one engine takes about 4 s. Every run is in `docs/CALIBRATION.md`.

### Stage 7
- Live torque within 10% of Solve at five speeds, on each of the three live grids.
- **Cross-plane over flat-plane V8, half orders: 15.9 dB, limit 20, fails** since headers have individual lengths. See `BLOCKED.md`.
- No clipping and no clicks in all seven engines at idle, half speed, redline and a throttle lift. All 280 planted clicks of -30 dB are found.
- Aliasing at most -63.9 dB (V12, redline), limit -60.
- V12 at redline: 41% of real time on the finest grid, no use of the heap in 10 s. Ten minutes each in the window, with 0 underruns and 60 fps: K20A2-sized four revved all the time, V12 at 8,200 rpm, 4 rotors at 9,000 rpm. `--long` repeats them.
- Throttle to sound, limit 50: V12 30.2 ms, Renesis 49.8, 4 rotors 48.4, which failed with 66.0 before stage 16 (`BLOCKED.md`, 6).
- Wall loss 0.89 to 1.12 of Kirchhoff's law. Open end within 0.04 of Levine and Schwinger.

### Rotary, R0 to R4
| | Measured | Target | Limits | |
|---|---|---|---|---|
| Piston numbers after the split (R0) | 4e-12 change at worst | the same | 1e-9 | pass |
| Renesis High Power, power | 220.3 hp at 8750 rpm | 238 at 8500 | 214.2 to 261.8 | pass |
| Renesis High Power, torque | 141.5 lb-ft at 5750 rpm | 159 at 5500 | 143.1 to 174.9 | **fails by 1.1%** |
| Renesis Standard Power, blind, power | 197.0 hp at 8000 rpm | 197 at 7200 | 167.5 to 226.6 | pass |
| Renesis Standard Power, blind, torque | 142.9 lb-ft at 6000 rpm | 164 at 5000 | 139.4 to 188.6 | pass |

- Live torque within 6.7% of Solve. Two rotors at 9,000 rpm: 41% of one core.
- Pulse rate exact in 7 of 8 cases. **1 rotor at 4000 rpm fails**: its third harmonic is loudest by 0.6 dB (`BLOCKED.md`, 5).
- A worn flank adds 66 dB at a third of shaft speed. A peripheral exhaust port raises the pressure 1.2 times as fast as a side port.
- At idle, side, bridge and peripheral intakes hold 37, 40 and 39% residual gas, and vary by 19, 110 and 384% from cycle to cycle. The bridge and peripheral engines lope because of it.

### Part 2, stages 8 to 13
- **8, maps and knock:** fuel and ignition maps, trace knock at the limit, damage from heavy knock that you hear and that lowers power.
- **9, turbo:** compressor map within 0.75% of measured points, surge and choke. **13B-REW, blind:** 265.9 hp at 6,500 rpm (255), 222.7 lb-ft at 5,000 (217). Its own peaks: 271.0 hp at 7,000, 230.1 lb-ft at 5,500. Reported only, no limit.
- **10, fields:** see `docs/FIELDS.md`. One cylinder in under a minute.
- **11, window:** curves of a 2 L four in 8 s, fields 23 s more. On a busy computer with sound on, 76 to 80 s in all. No underruns during Solve, 60 fps.
- **12, rendered block:** 190 engines looked at (presets, corners of the allowed sizes, every layout, turbos): all bodies closed, no two run through each other, headers and runners as long as the model says within 0.003%. V12: 93,840 triangles, 8 ms a frame. Ray-traced still 7 s.
- **13:** all 15 presets solve, rev and render. The `.deb`, laid over `/usr` in a private view, and the AppImage both start, play, solve, render and save. **Windows and macOS are untested.**

### Improvement run, stages 14 to 17
- **14, breathing:** the echo of the header reaches the exhaust valve within 7.3% of hand calculation, over 9 cases. Every step of header length moves the speed that suits the header down by at least 500 rpm.
- **15, sound:** no burns with the fuel off at 4,000 rpm, blowdown 13% of the fired one, sound 14.5 dB lower once the pipes are cold. Spark 15° later changes the wave by 55%, a 900 mm header by 65%. The sound made again from the solved flows alone differs by -151 dB.
- **16, temperature:** heat in minus out equals heat stored to rounding (limit 1%), chamber heat within 0.85%. Cold starts settle within the thermostat's range. Radiator at 0.4 of the fitted size: boils, 42% torque lost at least. At 1.5: 96 °C, no damage. Oil at 0 °C: 2.5 times the friction. Air 30 K hotter: 7% less torque, 4 points less knock margin. Live torque within 0.7% of before at 20 speeds, Solve the same to 9 digits. Heat 20 times faster: same sound within 0.002 dB, same speed.
- **17, driving:** each step of load costs at least 1,150 rpm at the same throttle. Six causes of lost power are named rightly, 12 healthy engines get no reason. In the window: cold, warm and overheating, looked at in `build/shots/17-{cold,warm,hot}.png`.
- V12 at redline: 37.5% of real time in the short test, against 40.7 before stage 16.
- The timed tests need a quiet computer. With another program on all 16 cores, the ten-minute runs counted 28 to 66 underruns and the V12 drew at 5 frames a second. On its own the same picture test gives 119. The limits are unchanged.

Memory stays far below 2 GB.
