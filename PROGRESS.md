# Progress

Read this first, then `git log`.

## Now
Stage 0 passes. Next: stage 1, gas properties and equilibrium.

## Measured
Machine: i7-13620H, 16 threads, 32 GB, NVIDIA RTX 4070 Mobile and Intel UHD, KDE Plasma on Wayland, WebKitGTK 2.54.4.

### Stage 0
- Viewport 720 × 540, 3,528 quads: 59.5 fps (limit 30). Request and transfer 2.5 ms, expand and draw 0.4 ms. The machine has a GPU, but the frame is drawn on the CPU.
- Sound: PulseAudio, real device, 60 s with 0 underruns while the window was resized 38 times.
