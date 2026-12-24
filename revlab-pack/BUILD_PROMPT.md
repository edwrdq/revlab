# revlab: build prompt

You are building **revlab** (placeholder name), an engine simulator that runs as a **desktop app: a C++ solver inside a Tauri 2 shell**. The user builds an engine (1 to 12 cylinders, inline, V or flat), tunes it, revs it, hears it, puts it on a dyno, looks at solved temperature, pressure, velocity and stress fields, and views it as a rendered metal block. The physics and chemistry are real: numbers on screen come from solved equations, never from a curve drawn to look right.

Read these before writing code. They sit next to this file.

| File | What it is |
|---|---|
| `UI_SPEC.md` | The interface, taken from the approved prototype |
| `RENDER_SPEC.md` | The rendered block view, in an old CAD and early raytracer style |
| `SPECS.md` | Real engine data with sources, and what is still unknown |
| `reference/` | Reference results computed with Cantera, plus the exact Sod solution. Your tests compare against these. See `reference/README.md` |
| `mechanism/` | A published 143-species iso-octane mechanism with its licence |
| `prototype/`, `screenshots/` | The approved look. **Every number, field and sound in the prototype is fake.** Copy the look and behaviour, never the formulas |

This pack may be in a subfolder of the repo. Leave its files unchanged, and copy what the build needs.

## 1. Ground rules

1. **Never fake a result.** No hardcoded dyno numbers, no lookup of a known engine by name, no curve shaped to hit a target. If something is not solved yet, the UI says so.
2. **Never loosen, skip or delete a test to pass it.** Reference files are read-only. If you believe a test in this document is physically wrong, write the argument and the evidence in `BLOCKED.md`, leave the test failing, and move on to work that doesn't depend on it.
3. **Work in stage order.** Start a stage when the one before passes. After each stage, run every earlier stage's tests too.
4. **Languages.** C++20 for everything that computes, draws the viewport or makes sound. Rust only for the thin Tauri shell. Plain TypeScript, HTML and CSS for the window around it. No Python anywhere in the project, no recorded engine samples, no UI framework needed.
5. **Dependencies.** Keep them few and permissively licensed: CMake, Tauri 2, miniaudio (one C file, public domain or MIT-0) for sound output, a small test library, a WebDriver test runner. Write the solvers yourself. List everything with its licence in `CREDITS.md`.
6. **Prior art.** Ange Yaghi's *Engine Simulator* (`ange-yaghi/engine-sim`, MIT) is similar. Credit it as inspiration. Don't copy its code.
7. **This is someone's daily laptop.** Run builds and long solves under `nice -n 19` with at most 4 jobs. CPU only for the solver. Don't install system packages yourself. If one is missing, say exactly which command to run, and carry on with what doesn't need it.
8. **Commit every working step** with a clear message. Never commit build output or downloaded toolchains. Don't push unless asked.
9. **Cite.** Every engine spec goes in `docs/SPECS.md` with a source, or is marked `estimate`. Every correlation has its source in a comment beside the constants.
10. **SI units inside the core.** Convert only at the edge. Put the unit in the name where it helps (`p_Pa`, `theta_rad`).

### Files that keep the run on track

- `PROGRESS.md`: current stage, what passes, measured numbers, next step. Update it at each commit. After a context reset, read this file and `git log` first.
- `DECISIONS.md`: one short entry per real choice, with the reason.
- `BLOCKED.md`: only for things that stay failing after real effort. What was tried, the numbers, the best explanation.
- `check.sh`: runs the test suite. `./check.sh 3` runs stage 3, `./check.sh` runs everything. It prints one line per test with the measured value and the limit, one line per stage (`STAGE 3 PASS`), and ends with `ALL STAGES PASS` or a list of failures. It exits non-zero on any failure. Stages not built yet print `STAGE n NOT BUILT` and count as failures.

Keep the quick tests under about 5 minutes in total. Long ones (dyno, 10-minute audio) go behind `./check.sh --long`.

## 2. How it fits together

Three models of different cost share the same gas properties, chemistry tables, geometry and calibration.

| Model | Runs | What it does | Used for |
|---|---|---|---|
| **Live** | in real time, audio rate | two-zone cylinders joined by coarse 1D pipes | revving, gauges, sound, the live crank and pressure cursor |
| **Solve** | as fast as it can, on worker threads | same equations, fine pipe grid, each speed run until cycles repeat | power and torque, cylinder pressure, knock, emissions |
| **Field** | after Solve, for one cylinder at a time | 2D moving-mesh gas flow with a flame, plus heat conduction and stress in the metal | the coloured contour views |

Live and Solve are one code base with a different grid and time step, not two engines. Field takes its boundary conditions (port pressure, temperature, composition, wall temperatures) from Solve.

### The app

```
window (webview)   title bar, menus, tree, forms, charts, log, viewport canvas
      |  commands and small state as JSON, pixel frames as raw bytes
Tauri shell (Rust) thin: starts the engine, forwards calls, files, clipboard
      |  C interface, linked in statically
C++ core           Live, Solve, Field, viewport rasteriser, sound output
```

- `core/` is a C++ static library with a small, plain C interface: create, send command, read state, get frame, destroy. No C++ types or exceptions cross it. `src-tauri/build.rs` builds it with CMake and links it.
- **The Rust side has no physics and no logic worth testing.** If it grows past a few hundred lines, something is in the wrong place.
- **Sound never goes through the webview.** A C++ thread runs Live and fills a lock-free ring buffer, and the miniaudio callback drains it. The callback never allocates, locks or logs.
- **The viewport is drawn in C++, not in the webview.** A small software rasteriser makes both the contour section and the solid block as 8-bit indexed pixels with a 256-colour palette. The frame goes over as raw bytes (`tauri::ipc::Response`, or a custom protocol if that measures faster), and the page expands it and puts it on a canvas, scaled up without smoothing. Labels, legend and readouts are drawn by the page on top so text stays sharp.
- Charts, forms and the log are ordinary page elements.
- `tools/` is a command line program on the same library: `solve`, `sweep`, `tables`, `wav`, `frame` (writes a viewport image). Tests use it, so physics can be checked with no window open.

Why draw natively: on Linux, Tauri uses WebKitGTK. Its WebGL can silently fall back to a software path with no error, and [Tauri's own guide](https://v2.tauri.app/develop/debug/linux-graphics/) advises a non-WebGL fallback. In a trial of WebKitGTK 2.52 on a 4-core machine with **no GPU**, drawing the prototype's kind of mesh with canvas calls ran at 18 fps for 1,700 cells and 12 fps for 3,500, while putting a ready-made 720 × 540 indexed frame on a canvas ran at 60 fps. A real GPU will do better on the first two, but the native route is fast everywhere, and it suits a 1990s look. **Don't use WebGL.**

Linux graphics trouble: some NVIDIA setups show a blank window or crash. Follow the order in the guide above: kernel mode setting, `__NV_DISABLE_EXPLICIT_SYNC=1`, `WEBKIT_DISABLE_DMABUF_RENDERER=1`. Set one from code only when this machine is shown to need it and NVIDIA is detected.

Suggested layout: `core/`, `tools/`, `src-tauri/`, `ui/`, `tests/`, `data/` (engine files and generated tables), `docs/`.

**Out of scope:** a browser version, WebAssembly, and the project's website. Low memory use is not a goal: spend memory on finer grids, tables and stored frames when it buys accuracy or speed. State the total in `PROGRESS.md` if it passes 2 GB.

### Chemistry in real time

Detailed kinetics are too slow for audio rate, so solve them ahead of time and store the answers:

1. The C++ `tables` tool runs the detailed chemistry natively and writes compact binary tables.
2. Tables: burned gas equilibrium state over (T, p, φ), and ignition delay over (T, p, φ, residual fraction).
3. Live, Solve and Field interpolate those tables. NO is integrated with finite-rate kinetics during the run, because it freezes far from equilibrium.

The tables are generated by code in this repo from the mechanism, and a test rebuilds a sample of points and compares. That is what makes the knock and flame temperatures real chemistry.

### Speed budget

A scalar HLLC update for an ideal gas measured about 15 ns per cell per step at first order and 24 ns at second order on one ordinary cloud CPU core. Expect real gas properties to cost a few times that. Rough sum for a 4-cylinder: about 5.4 m of pipe at 25 mm is about 220 cells, and 48,000 steps a second is about 10 million cell updates a second. At 50 ns each that is half of one core. A V12 is about three times that, so split banks across threads or vectorise across pipes.

- The explicit time step limit is dx / (|u| + c). Hot exhaust can reach 1,000 to 1,300 m/s for |u| + c, so 25 mm cells and one step per 48 kHz sample are near the limit. Check it every step and split the step when needed.
- Live may use coarser cells or fewer pipes for 8 to 12 cylinders. If it does, the status bar says so.
- Never drop below real time silently. If the machine can't keep up, coarsen, then say so.

## 3. Physics to implement

Use these forms unless you find a better sourced one. Record any change in `DECISIONS.md`.

**Gas.** Mixture of ideal gases with temperature-dependent properties from NASA polynomials. Species: iso-octane, O2, N2, CO2, H2O, CO, H2, OH, H, O, NO, N, Ar. Gasoline is modelled as iso-octane chemistry. The UI's air to fuel number is the familiar gasoline one, so φ = 14.7 / AFR.

**Geometry.** Exact slider-crank with rod length, optional pin offset, pent-roof chamber with clearance volume from the compression ratio.

**Cylinder, two zones.** Unburned and burned gas share one pressure, each with its own temperature and composition. Energy and mass conserved with valve flow, wall heat and piston work. Burned gas composition from equilibrium (tables), CO oxidation freezing on expansion is optional.

**Combustion.** Turbulent flame entrainment, not a Wiebe curve:
- dm_e/dt = ρ_u A_f (u' + S_L)
- dm_b/dt = ρ_u A_f S_L + (m_e − m_b)/τ, with τ = λ/S_L and λ the Taylor microscale
- A_f from a sphere growing from the plug, cut by the real chamber and piston
- u' from a zero-dimensional turbulence model: made by intake flow, decaying, raised by compression
- S_L for iso-octane from a published fit made for 300 to 950 K and 1 to 120 bar (source in `SPECS.md`), in m/s, with T0 = 298.15 K and p0 = 1 atm:
  S_L = 4100 (T_u/T0) (p/p0)^a exp(−b/(T_u + g)), times a residual gas factor (1 − 2.1 f), where f is the residual mass fraction
  - φ ≤ 1.12: a = −0.4017φ² + 0.8385φ − 0.6978, b = −56127φ² + 113882φ − 18604, g = −7228φ² + 14939φ − 3899
  - φ > 1.12: a = (−0.6462φ² − 4.6965φ − 20.1954)/100, b = −49374φ² + 98754φ − 10132, g = −7259φ² + 15007φ − 3938
  - The older Metghalchi and Keck fit reads differently at engine conditions, so use it only as a comparison.

Burn duration, peak pressure and best spark timing must come out of this. They are never inputs.

**Knock.** Livengood-Wu integral ∫dt/τ in the unburned zone, with τ from the mechanism table. Knock happens if it reaches 1 before the flame gets there; severity follows the unburned mass left at that moment. Iso-octane is 100 octane, so scale τ by (ON/100)^3.402 for pump fuel (the octane term of Douaud and Eyzat). Keep the full Douaud-Eyzat correlation, τ[ms] = 17.68 (ON/100)^3.402 p[atm]^−1.7 exp(3800/T), as a cross-check only. It has no negative temperature coefficient region, and the reference data does.

**NO.** Extended Zeldovich in the burned zone. GRI-Mech 3.0 constants, cm³/mol/s, T in K:
- N + NO → N2 + O: 2.70e13 exp(−178.6/T)
- N + O2 → NO + O: 9.00e9 T exp(−3270.9/T)
- N + OH → NO + H: 3.36e13 exp(−193.7/T)
- reverse rates from equilibrium

**Wall heat.** Woschni: h = 3.26 B^−0.2 p^0.8 T^−0.55 w^0.8, with p in kPa, B in m, w in m/s, h in W/m²K, and w = C1 S_p + C2 (V_d T_r)/(p_r V_r) (p − p_motored); C1 = 6.18 for gas exchange and 2.28 when closed; C2 = 0 before combustion and 3.24e-3 after. Sources differ on the temperature exponent (−0.53 or −0.55): pick one, cite it.

**Pipes.** 1D compressible flow with varying area, wall friction, wall heat and carried composition. Second-order finite volume (MUSCL-Hancock with HLLC, or similar). Boundaries: valves as orifices with lift-dependent discharge coefficient and choking, junctions that conserve mass and energy, throttle, open end, plenum volumes. Runner and header length must matter because waves travel, with no tuned-length formula anywhere.

**Valves and cams.** Real lift profiles from duration, lift and lobe centre, with smooth acceleration. Two profiles and a crossover speed for VTEC, plus intake cam phasing.

**Friction.** Chen-Flynn form, FMEP = A + B p_max + C S_p + D S_p², with pumping work coming from the solved cycle, not from this term.

**Crank train.** Torque per cylinder from gas pressure and piston inertia, a flywheel, load from the dyno or free rev. Any crank layout and firing order.

## 4. Stages and tests

A stage is done when its tests pass and its results are written in `PROGRESS.md`.

### Stage 0: Skeleton
CMake core, command line tool, Tauri window, `check.sh`. Then prove the risky parts of the app **before any physics**, with throwaway content:
- A calculation in C++ returns the same number through the C interface, the Rust shell and the page, to 1e-12 relative.
- **Viewport path:** the C++ side makes a changing 720 × 540 indexed frame of about 3,500 coloured quads. The real window shows at least 30 fps over 20 seconds, measured from request to drawn. Record fps, transfer time and draw time in `PROGRESS.md`, and say whether the machine had a GPU.
- **Sound path:** a C++ sine wave plays for 60 seconds with zero underruns while the viewport runs and the window is resized. Where no sound device exists, use miniaudio's null device and say so.
- A WebDriver test opens the real app, clicks a button and reads a result.
- If the viewport misses its target, try a custom protocol, then fewer bytes per frame, then a smaller frame. Record what won. Settle this here, since stages 10 to 12 depend on it.

### Stage 1: Gas properties and equilibrium
- cp, h, s against `thermo_species.csv`: within 0.5% (for h, 0.5% of max(|h|, 10 kJ/mol)).
- Equilibrium at constant pressure and constant volume against `equilibrium_isooctane_air.csv`: temperature within 10 K, mole fractions above 1e-2 within 2%, those from 1e-4 to 1e-2 within 6%.
- Isentropic compression against `isentropic_compression.csv`: temperature within 2 K, pressure within 0.5%.
- Atoms conserved to 1e-10.

### Stage 2: Chemical kinetics
Read the mechanism, compute rates (elementary, three-body, falloff), integrate stiff systems with an implicit method, generate the tables.
- Ignition delay against every row of `ignition_delay_isooctane_air.csv`: within 5%. The rows include a region where delay gets *longer* as temperature rises. That must appear.
- NO growth against the Zeldovich column of `thermal_no.csv`: within 10% where the mole fraction is above 1e-5.
- Table lookups against direct integration at 200 random points inside the table range: 95% within 10%, all within 25%. Refine the grid until that holds.

### Stage 3: One cylinder, valves shut
- Motored, no heat loss, no friction: matches the variable-property isentrope at every crank angle within 0.5%.
- Energy balance over a fired closed cycle: work + heat + change in internal energy closes to 0.1% of fuel energy. Mass to 1e-10.
- With a fixed geometry and full charge, sweep spark timing: torque has a single maximum, and at that maximum peak pressure falls 8 to 22 degrees after top dead centre and half the mass is burned 4 to 14 degrees after. These are well-known ranges for real engines, and they must come out unprompted.
- Burn duration in crank degrees rises by less than 40% from 2000 to 6000 rpm (turbulence keeps pace with speed).
- Richer or leaner than about φ 1.1 burns slower. More residual gas burns slower.

- The flame speed function against `laminar_flame_speed.csv`: within 25% at 298 and 400 K, within 10% at 700 K and above (the fit is made for engine conditions).

### Stage 4: Pipes
- Sod tube, 200 cells, t = 0.2, against `sod_exact_t0.2.csv`: mean absolute density error at most 0.005. (A plain second-order minmod HLLC scheme gives about 0.0035, first order about 0.010.)
- Grid refinement 100, 200, 400 cells on a smooth wave: observed order at least 1.7.
- Closed-open pipe rings at c/4L within 2%, and closed-closed at c/2L within 1%.
- Steady flow through an area change matches the isentropic relation within 1%. Orifice flow matches the analytic value within 1%, below and above choking.
- Closed system with junctions: mass and energy conserved to 1e-9.

### Stage 5: Complete engines
Valves, manifolds, 1 to 12 cylinders, inline, V, flat.
- Every preset fires in its stated order at the intervals its real crank gives. The default V angles are 60 for V6 and V12, 72 for V10 and 90 for the rest; crank pins are explicit data, so uneven firing is possible when pins are shared.
- Cross-plane V8: pulses within one bank are unevenly spaced.
- Volumetric efficiency of an ordinary 4-valve engine peaks between 0.8 and 1.15 without boost.
- Changing only header length from 400 to 900 mm moves the torque peak to lower rpm. Same for intake runner length.
- Cycle to cycle: indicated pressure settles to within 0.5%.

### Stage 6: Dyno and calibration
Engine files for the Honda K20A2 and US-market F20C from `SPECS.md`. Write every unknown dimension as an estimate with its reasoning **before** the first F20C run, and commit that.
- Global constants you may calibrate, one set for all engines: turbulence intensity, turbulence decay, wall heat multiplier, friction A and C, valve discharge multiplier. Six numbers, each kept within its published or physically sensible range, stated in `docs/CALIBRATION.md`. Nothing engine-specific.
- **K20A2, calibrated:** peak power within 10% of 200 hp and within 500 rpm of 7400; peak torque within 10% of 142 lb-ft and within 900 rpm of 6000.
- **F20C, blind, same constants:** peak power within 15% of 240 hp and within 800 rpm of 8300; peak torque within 15% of 153 lb-ft.
- Brake thermal efficiency at full load between 20 and 38%, and exhaust temperature between 900 and 1300 K at peak power.
- If the blind test fails, look for wrong physics. Don't touch F20C estimates to fix it. Log every F20C run and its result in `docs/CALIBRATION.md`.
- After it passes or is documented as blocked, freeze the constants.

### Stage 7: Live engine and sound
Sound is the computed pressure at the tailpipe and intake mouth, radiated as a simple source (proportional to the rate of change of mass flow), with a muffler built from the same pipe pieces. A light output filter and limiter are fine. No samples, no added noise dressed up as engine sound, except turbulence noise scaled from solved flow and documented.
- Live torque within 10% of Solve at 5 speeds.
- Inline-4 at steady speed: strongest spectral peak within 2% of the firing frequency, rpm/30.
- Cross-plane V8: clear energy at half-order multiples of crank speed that a flat-plane V8 with the same parts lacks.
- `tools/wav` writes test sounds for idle, a rev, a limiter bounce and a full pull. No clipping, no clicks: the largest sample-to-sample jump at steady speed doesn't grow with run length.
- Speed, release build: 4-cylinder at 8400 rpm uses at most 50% of one core. V12 at 8400 rpm keeps up with real time using at most 3 threads.
- 10 minutes with zero audio underruns, counted in the audio callback, with the window open and the viewport moving (`--long`).
- Latency from throttle to sound at most 60 ms, including the ring buffer.
- A bare window with a throttle key, rpm readout, volume and preset picker.

**End of part 1.** Write in `PROGRESS.md` how to start the listening window, then finish. The user listens before part 2.

### Stage 8: Tuning
Fuel and ignition maps over rpm and load, cam profile and phasing, VTEC crossover, compression, header length, throttle, idle control, rev limiter (fuel cut).
- Default spark timing is the smaller of best torque and knock limit, found by the solver at Solve time. The UI's ignition field is an offset from that map.
- Too much advance causes knock, knock raises wall heat and accumulates damage, and damage costs power in a way the log explains.
- Raising compression raises torque until knock forces timing back. Lower octane moves that point down.
- Every control changes the result through the physics. A test changes each one and names the solved quantity that moved.

### Stage 9: Turbo
Compressor and turbine maps (real published shapes, non-dimensional, cited), shaft inertia, wastegate, intercooler, blow-off valve.
- Shaft power balance closes within 1% at steady state.
- Operating point stays between surge and choke on the map at full load, or the log warns.
- Lag: time to 90% of target boost at 2500 rpm is longer than at 5000 rpm, and grows with shaft inertia.
- Boost raises charge temperature and lowers the knock limit.

### Stage 10: Solved fields
**Gas.** A 2D section through the bore axis with the intake valve on the left and the exhaust on the right, as in the prototype. Use a variable-depth 2D formulation: the slab thickness at distance x from the axis is the bore chord 2√(R² − x²), so the section's volume and piston area match the real cylinder. Compressible flow on a mesh that moves with the piston, simple turbulence closure, valve openings fed by Solve's port state, and a flame front (level set or progress variable) moving at the same turbulent flame speed as the two-zone model.

**Metal.** Cycle-average heat conduction in piston, liner and head from the solved gas heat flux, with coolant and oil on the other side. Linear elastic finite elements for stress: piston and liner axisymmetric, head as an axisymmetric approximation, rod and crank as plane stress with thickness. Loads: gas pressure, inertia, heat expansion. Show von Mises stress through the cycle.

- Uniform flow on the moving mesh stays uniform to 1e-10.
- Motored cycle: mean pressure within 3% of the one-zone model at every crank angle, mass to 1e-6.
- Fired cycle: peak pressure within 12% of Solve, and mass burned at 20 degrees after top centre within 15 percentage points.
- A tumbling or jet-driven flow is visible on intake, and velocity vectors come from the solved field.
- Heat conduction through a slab and a cylinder wall matches the analytic answer within 1%.
- Stress in a thick-walled cylinder under pressure matches Lamé within 2%. A patch test is exact to 1e-9. Rod axial stress matches force / area at mid-shank within 5%.
- Metal temperatures at full load are sane: aluminium piston crown 480 to 650 K, liner 360 to 480 K.
- One cylinder at one speed solves in under 60 s on 4 threads. Use a mesh as fine as that allows, and show a refinement test in `docs/`. Store about 180 frames per cycle and play them back.

### Stage 11: The interface
Build `UI_SPEC.md` completely, on the real solver.
- Every control, menu item and typed command in the spec works. A WebDriver test in the real app drives each one.
- Side by side with `screenshots/`, layout and colours match at 1440 wide. The window can shrink to 1100 × 700 with nothing cut off, and below that it goes to one column.
- The prototype's "Demo" labels are gone, replaced by the real status text in the spec.
- Results go stale when the model changes and say so. Contours never show an old solution as if it were current.
- Builds save to and open from files, and share as a short code to paste. Codes and files from older versions still open.
- Solve on a 4-cylinder, 1500 rpm to the limiter, finishes in under 30 s on 4 threads and fills in the graph as it goes. The window stays responsive and the sound doesn't break up. Solve can be cancelled.

### Stage 12: Rendered block
Build `RENDER_SPEC.md`.
- Every preset renders in shaded, exploded and see-inside views, with the moving parts at the solver's crank angle.
- Geometry tests: no part intersects its neighbour through a full cycle in any preset at the extremes of bore, stroke and compression. Bore spacing, deck height and header length follow the model.
- At least 30 frames a second for a V12 at 720 × 540 on at most 2 threads, without disturbing the sound.
- Take screenshots of every preset, **look at them**, and fix what looks wrong before calling it done.

### Stage 13: Finish
- Presets: single 0.5 L, inline-4 (K20A2), inline-6 3.0 L, flat-4 2.5 L, cross-plane V8 5.0 L, V12 6.0 L. All load, solve, rev, sound different and render.
- `./check.sh --long` passes from a fresh clone, following only the README.
- `cargo tauri build` makes an installable package for this machine's system, and the installed app starts and passes a smoke test. Windows and macOS should compile in principle: say plainly that they are untested.
- `README.md` says what it is, how to run it, what is modelled, and **what isn't**: list the approximations honestly.
- `CREDITS.md` covers the mechanism, reference data, correlations, libraries and inspiration.

**End of part 2.** Summarise the measured numbers against the targets, and stop.

## 5. When you're stuck

- A solver that blows up: check the time step, then positivity, then boundaries. Shrink it to the smallest failing case and keep that as a test.
- A result that is off: find which conservation law or limit it breaks before changing constants.
- After three genuinely different attempts at one test, write it up in `BLOCKED.md` and go on with whatever doesn't depend on it. An honest failure beats a quiet fudge.
- Don't ask questions you can answer with a test. Do stop for anything that would delete the user's files, publish something, or cost money.
