# Progress

Read this first, then `git log`.

## Now
Stages 0 to 2 pass. Next: stage 3, one cylinder with valves shut.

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
