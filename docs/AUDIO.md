# Sound: what was wrong, and what was done

## 1. Diagnosis, before any change (2026-12-24)

Release build, window open on a hidden screen, picture drawing at 60 fps, sound going to the real device at 1% volume. Made with `node tests/app/record.mjs sounds/before`. It records exactly what the device was given, before the volume, and times every 2 ms block. Only the recorder was added first; the solver and sound code were as in commit 5c62fa1.

- **Block times** are shares of the 2 ms a block lasts. Above 100% the ring empties.
- **Jumps**: samples that the four around them don't lead to, more than 40 times the usual misfit there.
- **Between harmonics**: strongest line that isn't a multiple of the cycle frequency, against the loudest harmonic. Speeds are chosen so that folded (aliased) harmonics land half way between true ones.

| Engine | State | rpm | Grid | Mean block | p99 | Worst | Least in ring | Gaps | Clipped | Jumps | Between harmonics |
|---|---|---|---|---|---|---|---|---|---|---|---|
| k20a2 | idle | 803 | 0 | 45% | 64% | 88% | 26 ms | 0 | 0 | 53 |  |
| k20a2 | mid | 3949 | 0 | 70% | 85% | 100% | 26 ms | 0 | 0 | 0 | -53.9 dB |
| k20a2 | redline | 7896 | 0 | 69% | 82% | 95% | 26 ms | 0 | 0 | 0 | -67.8 dB |
| k20a2 | lift | 791 | 0 | 72% | 94% | 121% | 24 ms | 0 | 0 | 546 |  |
| f20c | idle | 847 | 1 | 40% | 63% | 79% | 26 ms | 0 | 0 | 149 |  |
| f20c | mid | 4498 | 1 | 51% | 65% | 78% | 26 ms | 0 | 0 | 0 | -65.8 dB |
| f20c | redline | 8993 | 1 | 50% | 63% | 84% | 26 ms | 0 | 0 | 228 | -62.4 dB |
| f20c | lift | 826 | 1 | 49% | 64% | 77% | 26 ms | 0 | 0 | 204 |  |
| single | idle | 1078 | 0 | 20% | 33% | 59% | 26 ms | 0 | 0 | 81 |  |
| single | mid | 3500 | 0 | 19% | 29% | 42% | 26 ms | 0 | 0 | 133 | -55.9 dB |
| single | redline | 7003 | 0 | 21% | 32% | 38% | 26 ms | 0 | 0 | 702 | -56.2 dB |
| single | lift | 3610 | 0 | 20% | 30% | 53% | 26 ms | 0 | 0 | 156 |  |
| inline6 | idle | 859 | 0 | 45% | 60% | 74% | 26 ms | 0 | 0 | 176 |  |
| inline6 | mid | 3500 | 0 | 56% | 69% | 79% | 26 ms | 0 | 0 | 0 | -66.3 dB |
| inline6 | redline | 7003 | 0 | 56% | 66% | 75% | 26 ms | 0 | 0 | 0 | -66.1 dB |
| inline6 | lift | 845 | 0 | 55% | 67% | 80% | 26 ms | 0 | 0 | 570 |  |
| flat4 | idle | 854 | 1 | 38% | 51% | 75% | 26 ms | 0 | 0 | 76 |  |
| flat4 | mid | 3250 | 1 | 52% | 65% | 73% | 26 ms | 0 | 0 | 0 | -52.5 dB |
| flat4 | redline | 6497 | 1 | 56% | 86% | 115% | 24 ms | 0 | 0 | 728 | -45.9 dB |
| flat4 | lift | 846 | 1 | 54% | 68% | 88% | 26 ms | 0 | 0 | 220 |  |
| v8 | idle | 850 | 0 | 58% | 74% | 91% | 26 ms | 0 | 0 | 46 |  |
| v8 | mid | 3500 | 0 | 73% | 95% | 116% | 24 ms | 0 | 0 | 403 | -44.2 dB |
| v8 | redline | 7003 | 0 | 74% | 92% | 107% | 24 ms | 0 | 0 | 0 | -57.0 dB |
| v8 | lift | 848 | 0 | 73% | 90% | 104% | 24 ms | 0 | 0 | 346 |  |
| v12 | idle | 897 | 2 | 68% | 85% | 106% | 24 ms | 0 | 0 | 705 |  |
| v12 | mid | 4101 | 2 | 70% | 91% | 108% | 24 ms | 0 | 0 | 0 | -18.2 dB |
| v12 | redline | 8199 | 2 | 70% | 84% | 103% | 26 ms | 0 | 0 | 0 | -46.2 dB |
| v12 | lift | 882 | 2 | 71% | 85% | 99% | 24 ms | 0 | 0 | 244 |  |

### The same with other programs running

Six busy programs at normal priority beside it, as with a browser and a build:

| | Mean block | p99 | Gaps in 6 s (lift: 4.5 s) |
|---|---|---|---|
| V8 idle / mid / redline / lift | 86 / 93 / 92 / 88% | 114 / 126 / 118 / 112% | 0 / 15 / 0 / 0 |
| V12 idle / mid / redline / lift | 104 / 103 / 107 / 107% | 127 / 126 / 134 / 134% | 114 / 78 / 178 / 171 |

On the real desktop with nothing else busy: no gaps, but single blocks up to 124% and the ring down to 20 of 35 ms.

### Causes

1. **Stutter: the solver misses real time.** The V12 needs 70% of real time on the coarsest grid with two threads, so any other load pushes it over. 556 gaps in 45 s when the machine is busy. Where the time goes for the V12 at 8600 rpm (16 µs of work for each 20.8 µs sample):
   - pipe ends, solved one at a time, about 30%
   - pipe cells about 33%
   - cylinders about 18%
   - The second thread gains only 1.25 times, because it is handed work and waited for three times per step.
2. **Stutter: work that doesn't belong on the sound thread.** Every spark builds two tables of 23,688 numbers and allocates memory for a third; every spark search allocates and copies a whole cylinder with those tables (about 200 KB); two mutexes are tried. Worst blocks are 1.3 to 1.8 times the mean.
3. **Stutter: the rescue is worse than the fault.** When a second of sound takes more than 92% of a second, the app stops the device, builds a coarser engine, times it, and starts from silence. That is a gap of tenths of a second, on the engine that is already struggling.
4. **Crackle: the sound source has a real fault.** One jump for every time the flow in the tailpipe turns round: 58 jumps for 58 reversals per second (V8, 3500 rpm), 60 for 63 (V8 idle), 100 for 100 (V12 near idle). The source was d(mass flow)/dt. Exhaust leaves at 0.38 kg/m³ and air comes back at 1.16, so with the speed of the gas perfectly smooth the slope of the mass flow changes 2.8 times from one sample to the next. The outside air doesn't feel mass, it feels the volume pushed into it. No clipping anywhere.
5. **Aliasing and lines that don't belong.** With a repeatable engine (fixed spark search), folded harmonics are at -41 dB (flat-4, 3250 rpm), -43 dB (V8, 3500), -52 dB (V8, 7003), -45 dB (V12, 4101) and -56 dB (V12, 8199); the other engines are at -60 or below. The worst ones are the speeds with flow reversal: a kink holds harmonics without end, and those above 24 kHz fold back. The V12 at 4101 rpm also has a line at 55 Hz, -18 dB: on the coarsest grid its cycles don't settle (96% alike).
6. **Saw synth.** 95.6% (4100 rpm) and 100.0% (8200 rpm) of the V12's energy lies at multiples of one bank's firing rate, and each cycle is the same as the last to 0.0001 to 0.01%. All 12 cylinders and headers are identical, so what is left is one evenly spaced series of lines, which is what a saw oscillator makes. The V8 has only 3 to 24% there, thanks to its uneven banks. The coarsest grid also takes 6.5 dB out of 500 to 1000 Hz and 9 dB out of 1000 to 2000 Hz at 4100 rpm.

## 2. What was done

### Stutter and crackle

- The sound thread allocates nothing, takes no lock and reads no file. The spark search works on memory set aside at the start, and pictures pass through three buffers without a lock.
- Pipe cells are in single precision and vectorised, pipe ends are solved four at a time, and two threads share the pipes. The V12 at redline takes 50% of real time on the finest grid. Before, it took 70% on the coarsest.
- The sound source is the change of the volume flow at the mouth, not of the mass flow. That was the cause of the crackle.
- Every step is one sound sample. A changing number of steps was heard as ticks.
- If a second of sound takes over 85% of a second, a coarser engine is built beside the running one and takes over its gas. The sound goes on.

- **The two gas threads no longer get in each other's way.** After part 2 the V12 averaged 60.5% over 10 minutes in the window, against the limit of 60, with 0 underruns. One thread alone needed 61% of real time, so two should have needed about 31% each, but took 35 and 42. The array loops of the second half ran 1.5 to 2 times slower than alone. Cause: the cells of both halves lay back to back in some 35 arrays, and the processor reads ahead up to the end of a 4 KB page, so the first thread kept pulling in cells the second was writing. A gap of 64 cells did not help, a gap of a whole page did: 47.4 to 41.5%. Looking only at the pipe ends both threads share, not at all of them, gave a little more: 41.3%. Solve and the sound of the V12, V8, K20A2 and 4-rotor are the same to the last bit. In `V12 at redline, time and memory` it went from 48.7 to 40.7%.

### Tone

All of this is in the live engine only. Solve gives the same numbers as before: within about 1e-6 at 4000 and 6000 rpm, and within 0.07% of torque at 2000 rpm, where rounding makes the spark search stop one small step away.

| What | Size | Where it comes from |
|---|---|---|
| Turbulence met by each burn | 10% standard deviation | estimate |
| The same, fixed per cylinder | 2% | estimate |
| Valve flow and fuel per cylinder | 1.5% each | estimate |
| Header lengths | 0.3 of the distance from port to collector | estimate, see below |
| Second bank's pipe | 3% longer | estimate |
| Pipe wall loss | Kirchhoff's law, within 22% from 40 to 4000 Hz | theory |
| Open end | resistance and mass of the air outside, 0.6133 radii of extra length | Silva et al., arXiv 0811.3625 |
| Jet noise | 3e-5 ρ U⁸ D² / c⁵ | Lighthill's law. The constant is the one NASA reports use; I have not traced it to one page |
| Pitch of the jet noise | 0.2 U / D | estimate |

None of these was changed after a test result. I searched for measured header length spreads and found none published. One forum post speaks of about 2 inches between the tubes of a set. The V8 here has 95 mm between its shortest and longest, so 0.3 may be high.

Full scale is 25 Pa (it was 14).

### After, in the window

| Engine | State | rpm | Grid | Mean block | p99 | Worst | Least in ring | Gaps | Clipped |
|---|---|---|---|---|---|---|---|---|---|
| k20a2 | idle | 805 | 0 | 35% | 48% | 60% | 16 ms | 0 | 0 |
| k20a2 | mid | 3950 | 0 | 30% | 44% | 76% | 16 ms | 0 | 0 |
| k20a2 | redline | 7897 | 0 | 29% | 40% | 56% | 16 ms | 0 | 0 |
| k20a2 | lift | 778 | 0 | 34% | 49% | 61% | 16 ms | 0 | 0 |
| f20c | idle | 856 | 0 | 35% | 49% | 67% | 16 ms | 0 | 0 |
| f20c | mid | 4499 | 0 | 30% | 44% | 118% | 16 ms | 0 | 0 |
| f20c | redline | 8994 | 0 | 30% | 41% | 49% | 16 ms | 0 | 0 |
| f20c | lift | 844 | 0 | 34% | 47% | 60% | 16 ms | 0 | 0 |
| single | idle | 1094 | 0 | 16% | 26% | 58% | 16 ms | 0 | 0 |
| single | mid | 3501 | 0 | 13% | 22% | 58% | 16 ms | 0 | 0 |
| single | redline | 7004 | 0 | 14% | 22% | 62% | 16 ms | 0 | 0 |
| single | lift | 3595 | 0 | 15% | 23% | 57% | 16 ms | 0 | 0 |
| inline6 | idle | 859 | 0 | 35% | 48% | 66% | 16 ms | 0 | 0 |
| inline6 | mid | 3501 | 0 | 30% | 41% | 59% | 16 ms | 0 | 0 |
| inline6 | redline | 7004 | 0 | 30% | 42% | 52% | 16 ms | 0 | 0 |
| inline6 | lift | 845 | 0 | 33% | 49% | 69% | 16 ms | 0 | 0 |
| flat4 | idle | 853 | 0 | 37% | 49% | 69% | 16 ms | 0 | 0 |
| flat4 | mid | 3250 | 0 | 31% | 43% | 53% | 16 ms | 0 | 0 |
| flat4 | redline | 6498 | 0 | 30% | 43% | 62% | 16 ms | 0 | 0 |
| flat4 | lift | 845 | 0 | 34% | 47% | 54% | 16 ms | 0 | 0 |
| v8 | idle | 849 | 0 | 45% | 64% | 93% | 16 ms | 0 | 0 |
| v8 | mid | 3501 | 0 | 41% | 56% | 76% | 16 ms | 0 | 0 |
| v8 | redline | 7004 | 0 | 41% | 59% | 95% | 16 ms | 0 | 0 |
| v8 | lift | 847 | 0 | 43% | 59% | 74% | 16 ms | 0 | 0 |
| v12 | idle | 866 | 0 | 60% | 87% | 111% | 15 ms | 0 | 0 |
| v12 | mid | 4101 | 0 | 55% | 81% | 104% | 16 ms | 0 | 0 |
| v12 | redline | 8200 | 0 | 50% | 69% | 83% | 16 ms | 0 | 0 |
| v12 | lift | 899 | 0 | 57% | 85% | 101% | 16 ms | 0 | 0 |

**Repeated after the rotaries and part 2**, with the ring at 16 ms instead of 25 and the new window, music playing and a browser open: V8 38 to 41% at all four states, V12 55 to 61%, all others at most 43%. No gaps and no clipping in any of the 28 recordings, at least 7.5 ms left in the ring, 60 fps.

**V12, share of energy at multiples of one bank's firing rate** (it was 95.6% at 4100 rpm and 100% at 8200, on the old grid):

| rpm, full throttle | All cylinders alike | As the app plays it |
|---|---|---|
| 2500 | 100.0% | 86.8% |
| 4101 | 100.0% | **99.5%** |
| 8200 | 100.0% | 63.3% |

At 4100 rpm and full throttle the V12 is still almost one evenly spaced series of lines. The variation is there (one cycle is 0.999 like the next) but small beside the firing note. Making it larger would mean choosing the sizes above by ear, so it stays.

### How clicks are looked for

- The detector marks samples more than 40 times further out of line than usual. **It can't be used on sound with jet noise.** With steps of known size planted in the sound, it found 0 of 60 at -10 dB in the F20C and the V12 at redline, because the hiss raises what is usual.
- So the test plays every engine with only the hiss switched off, and also plants ten steps of -30 dB in each sound. It must find 90% of them. It finds all 280, and no others.
- For the same reason this table has no column for clicks. In the wav files the detector also marks single peaks of hiss: 10 in the V12 lift, for example.
- A change of grid used to tick, because the new engine did not know the last speed of the gas at the walls. It is carried over now: the largest step at the change is 0.99 of the largest elsewhere.

## 3. From the burn to the speaker

Followed through the code in December 2026. Line numbers are those of the commit that added this section. One sound sample is one step of the engine, 1/48000 s.

| Step | What happens | Where |
|---|---|---|
| 1. Block | The sound thread asks for 96 samples | `core/src/audio.cpp:61`, `core/src/app.cpp:224` |
| 2. Sample | The live engine takes one step of the same `Engine` that Solve uses | `core/src/live.cpp:224`, `core/src/engine.cpp:533` |
| 3. Burn | A flame front eats the fresh gas; two zones, pressure from the first law | `core/src/cylinder.cpp:300`, pressure at 402 |
| 4. Blowdown | The valve or port opens by its cam or geometry | `core/src/engine.cpp:313`, flow at `core/src/pipes.cpp:437` |
| 5. Pipes | The pulse runs through header, collector, pipe, muffler and tailpipe: 1D gas dynamics with friction and heat | `core/src/engine.cpp:344`, `core/src/pipes.cpp:342` |
| 6. Mouth | The outside air answers the moving gas with its mass and radiation loss; the volume flow out of the mouth is read | `core/src/pipes.cpp:353`, `core/src/live.cpp:228` |
| 7. Air | Sound pressure is the change of that flow: p = ρ/(4πr) dQ/dt, for both tailpipes and the intake mouth, each with its delay | `core/src/live.cpp:284` to 292 |
| 8. Limits of the ear and the grid | High pass 20 Hz, low pass 9 kHz | `core/src/live.cpp:294` |
| 9. Limiter | Turns the sound down ahead of a peak above 0.855 of full scale | `core/src/live.cpp:300` to 303 |
| 10. Device | A ring of 16 ms, the volume, the sound card | `core/src/audio.cpp:35` |

Steps 6 to 10 read no setting of the engine but the tailpipe's diameter and area, for the hiss. Speed, throttle, spark, fuel, header length and the number of cylinders reach the sound only through the gas.

### What is not solved live

- **Hiss of the jet** (`live.cpp:166`): random noise. Its strength and pitch follow the solved speed at the mouth by Lighthill's law. Turbulence itself is far too fine to solve.
- **Differences between cylinders and cycles** (`engine.cpp:84` to 88, 173, 204 and 369): drawn at random with the sizes in the table above. They change the engine, not the sound.
- **Spark:** a map in speed and pressure (`live.cpp:129`), corrected all the time by the search Solve uses (`live.cpp:133`). The answer comes a few cycles late.
- **Burned gas and ignition delay:** read from tables solved ahead, `data/tables.bin`.
- **Turbulence, wall heat, friction and wall loss in the pipes:** laws with constants, as in Solve. The walls' temperatures are live since stage 16 (`docs/TEMPERATURE.md`). They reach the sound only through the gas.
- **Idle valve, rev limiter and pedal** (`live.cpp:197`, 201, 187): controllers, as in a car's computer. Idle also moves the spark.
- **Collectors, plenum and muffler chambers** are volumes without waves inside. The muffler has no packing.
- **Outside:** open air, no walls, floor or car. The noise of the metal, valves, gears and turbo wheels is missing.
- **Above 9 kHz** little is left but hiss, since the cells are 28 mm or longer.

No recording and no oscillator is used. The one sine wave in the code (`app.cpp`, command `sound sine`) is a test tone.

### Proof

Stage 15 tests this on every run:

| Test | Result |
|---|---|
| Fuel cut at 4000 rpm, speed held | no burns; the pressure jump as the exhaust valve opens falls from 0.50 to 0.07 bar; the sound falls 14.6 dB. What is left is air being pumped. With fuel again the old wave comes back within 1% |
| Spark 15° later, no other change | the wave is 57% different, 1.7 dB louder. The same engine twice: 0% |
| Header 900 instead of 400 mm | the wave is 64% different |
| The sound made a second time in the test, from the solved flows at the mouths alone | the same to -152 dB, for the K20A2, V8 and Renesis |

**Nothing was found to be faked, so nothing had to be fixed.** One thing was added: the live engine can shut its injectors at any speed, which the first test needs.
