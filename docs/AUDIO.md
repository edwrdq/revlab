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
