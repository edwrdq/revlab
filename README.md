# revlab

An engine simulator for the desktop. You set the size and shape of a petrol engine, piston or rotary, and revlab works out its power and torque, the gas in its cylinders, the heat and stress in its metal, and the sound it makes. The sound is not made of recordings: it is the pressure that the simulated gas sends out of the tailpipe, worked out as you listen.

- 15 example engines: Honda K20A2 and F20C, a single, an inline-6, a flat-4, a cross-plane V8, a V12, both US versions of the Mazda Renesis, the turbocharged 13B-REW, and rotaries with one to four rotors
- Live engine with sound, full pulls, rev limiter, knock and the wear it causes
- Live temperatures: cold starts, warm-up, thermostat, radiator, fan, overheating and its damage
- Gauges, throttle and an adjustable load, and one line that says what is costing power
- Solve: power and torque curves, then temperature, pressure, gas speed, metal temperature and stress over a whole cycle
- A 3D model built from the same numbers, with section, exploded view and ray-traced stills
- Fuel and ignition maps, turbocharger, header and runner lengths, cams, ports, share codes and files

## Run it

Linux on a 64-bit Intel or AMD processor from about 2013 or later (it needs AVX2 and FMA). The V12 needs one fast core at half load. No graphics card is used.

You need a C++20 compiler, CMake 3.20, Rust, Node.js 20 and WebKitGTK 4.1.

| System | Command |
|---|---|
| Arch | `sudo pacman -S --needed base-devel cmake rust nodejs npm webkit2gtk-4.1` |
| Debian, Ubuntu | `sudo apt install build-essential cmake cargo nodejs npm libwebkit2gtk-4.1-dev` |
| Fedora | `sudo dnf install gcc-c++ cmake cargo nodejs npm webkit2gtk4.1-devel` |

Only Arch (CachyOS) was tried. If your system's Rust is too old for Tauri, use https://rustup.rs.

```
npm --prefix ui ci
npm --prefix ui run build
cargo build --release --manifest-path src-tauri/Cargo.toml
./src-tauri/target/release/revlab
```

If CMake is not on your PATH, set `CMAKE` to its full path first.

### In the window

1. Pick an engine under **Example engines**, or change numbers in the **Model** column.
2. Press **Sound off** to turn the sound on. The engine idles.
3. Hold **Hold to rev**, or the space bar.
4. Under the picture, set **Throttle** and **Load** and watch the gauges. Blue is cold, amber is worth watching, red does damage. Below them stands what costs power, if something does. **Cooling** has the air temperature, radiator, thermostat, fan, cold or warm start, and **Heat speed**, which makes only the heat run faster.
5. Press **Solve** for the curves. The fields follow after about half a minute.
6. Choose **Temperature**, **Pressure**, **Velocity**, **Stress** or **Solid model**. In the solid model, drag to turn, scroll to zoom, click a part to select it.

Everything can be typed too. `HELP` lists the commands, for example `BORE,90`, `PULL`, `EXAMPLE,v12`, `START,COLD` or `BRAKE,50`.

### Without the window

`./check.sh 0` also builds `build/revlab-tool`:

```
./build/revlab-tool sweep data/engines/k20a2.json
./build/revlab-tool wav data/engines/v12.json pull v12.wav
```

## Test it

```
./check.sh            # every stage, about 25 minutes
./check.sh 5          # one stage
./check.sh --long     # with the 10-minute sound tests, the fields of every example and the packages, about an hour and a half
```

Each line shows the measured value and its limit. **Some tests fail, on purpose left as they are.** They are listed with numbers and what was tried in [BLOCKED.md](BLOCKED.md).

The window tests also need `WebKitWebDriver` (Arch: `webkitgtk-6.0`, Debian and Ubuntu: `webkit2gtk-driver`) and a sound device. They play at 1% volume. With KDE's `kwin_wayland` installed they run on a hidden screen, otherwise a window opens. The sound tests time the solver, so leave the computer alone while they run.

`--long` builds the packages, which needs the Tauri tool, `cargo install tauri-cli --version "^2" --locked`, and `bwrap` to try them without installing.

## Make a package

```
scripts/package.sh
```

makes a `.deb`, an AppImage and, on Arch, a pacman package (`sudo pacman -U packaging/arch/revlab-*.pkg.tar.zst`). It needs the Tauri tool above. The first run downloads linuxdeploy from GitHub.

**Windows and macOS are untested.** The code avoids what would rule them out, but nobody has compiled or run it there.

## What is modelled

- **Gas in the chamber:** two zones, burned and unburned, with real gas properties and equilibrium chemistry. A turbulent flame crosses the chamber's true shape. Heat goes to the walls (Woschni). NO forms at a finite rate.
- **Knock** from ignition delays of a 143-species iso-octane mechanism, solved ahead of time into a table.
- **Pipes:** one-dimensional gas dynamics in every runner, header and exhaust pipe, with friction, heat, collectors and open ends. Waves in the pipes are what tune the engine and what you hear.
- **Rotary engines** with their own geometry, side, bridge and peripheral ports, two plugs, seals that leak.
- **Turbocharger** with shaft inertia, a compressor map that surges and chokes, and a wastegate.
- **Fields:** the gas in two dimensions on a moving mesh, with its valves or ports; the metal as finite elements for heat and stress.
- **Sound:** the change of flow at each tailpipe and at the intake mouth, plus the hiss of the exhaust jet. Cylinders and cycles differ a little, as in real engines.

## What isn't, and what is only approximate

**How well it matches real engines.** Two engines were used to fit the constants, the K20A2 and the Renesis High Power. The others were run once and not adjusted to.

| | Simulated | Real |
|---|---|---|
| Honda K20A2 (fitted) | 188.5 hp at 7750 rpm, 136.5 lb-ft at 6750 | 200 at 7400, 142 at 6000 |
| Honda F20C | 198.2 hp at 8250 rpm, 141.6 lb-ft at 6250 | 240 at 8300, 153 at 7500 |
| Renesis High Power (fitted) | 220.3 hp at 8750 rpm, 141.5 lb-ft at 5750 | 238 at 8500, 159 at 5500 |
| Renesis Standard Power | 197.0 hp at 8000 rpm, 142.9 lb-ft at 6000 | 197 at 7200, 164 at 5000 |
| 13B-REW with turbo | 271.0 hp at 7000 rpm, 230.1 lb-ft at 5500 | 255 at 6500, 217 at 5000 |

Don't use it to choose parts for a real engine. In particular:

- **Header length is unvalidated.** In the test engine a longer header moves the torque peak slightly up. It should move it down.
- **Torque peaks come at too high a speed** in the K20A2 and the Standard Power Renesis, and high-revving engines come out weak.
- **Many sizes are estimates:** cam timing, valves, pipe lengths and diameters of most examples. Makers don't publish them. `docs/SPECS.md` says which.
- **The made-up examples** (single, inline-6, flat-4, V8, V12, and the one, three and four rotor rotaries) match no real engine.

**Left out of the physics:**
- Richer mixture and later spark in a cold engine, oil pressure, and wear from cold oil. Solve is always warm and well cooled.
- Fuel spray and wall film. Fuel is petrol only, treated as iso-octane with an octane number. No diesel, no direct injection, no lean stratified burning.
- CO and unburned fuel at the tailpipe. NO is worked out.
- Valve spring motion. Above the speed where valves would float you get a warning, not float.
- Twisting and shaking of the crank. Mechanical noise of valves, chains, gears and block: you hear only gas.
- Catalytic converter, silencer packing, room and car around the engine. Bends in pipes count for nothing.
- The turbocharger is always one per exhaust system. The 13B-REW's twin sequential pair is run as one.

**Approximate where it looks exact:**
- The fields are two-dimensional cuts. Their average pressure and heat release are those of the main model; the swirl of gas across the cut is not there. They are solved at one speed, for one cylinder; other cylinders show the same picture at their own angle.
- Stress is linear and uses round numbers for the metals. It shows where parts are loaded, not when they break.
- The live engine uses a coarser grid than Solve and agrees with it within about 10% of torque.
- How much cylinders and cycles differ is estimated. So is how fast knock and overheating wear the engine, and most sizes of the cooling system ([TEMPERATURE](docs/TEMPERATURE.md)). All cylinders share one set of temperatures.
- In the solid model, everything the solver uses has its true size. Walls, bolts, belts, covers and the pan are drawn to look right.

## Where things are

| | |
|---|---|
| `core/` | solver, sound, drawing, all in C++20 |
| `src-tauri/` | window, a thin shell in Rust |
| `ui/` | page, plain TypeScript, HTML and CSS |
| `data/` | engines, chemistry tables |
| `docs/` | [CALIBRATION](docs/CALIBRATION.md), [AUDIO](docs/AUDIO.md), [TEMPERATURE](docs/TEMPERATURE.md), [FIELDS](docs/FIELDS.md), [SPECS](docs/SPECS.md) |
| `revlab-pack/`, `revlab-rotary/` | the briefs this was built from, with reference data |

Why things are done as they are: [DECISIONS.md](DECISIONS.md). Sources and licences: [CREDITS.md](CREDITS.md). State of the work: [PROGRESS.md](PROGRESS.md).
