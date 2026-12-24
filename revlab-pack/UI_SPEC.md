# Interface spec

This is a Tauri desktop window. The look is a 1990s engineering workstation: finite element and CFD software on a Motif desktop. The approved design is `prototype/Analysis.dc.html` with `screenshots/`. That file needs its design tool to run, so read it as source and look at the screenshots. Copy its layout, words and behaviour. Its formulas (`torque`, `knock`, `bar`, `field`, `hum`) are placeholders and must not be reused.

## Style

| Element | Value |
|---|---|
| Desktop and panels | `#aeb7bf` |
| Buttons | `#b9c2ca`, hover `#c8d0d7`, pressed `#98a3ad` |
| Bevels | 2px, light `#eef2f5` top and left, dark `#55606a` bottom and right. Reversed when pressed and for sunken fields |
| Title bar, selection | `#12307c` with white text |
| Panel headers | `#5b6f86`, white bold 14px, 24px high |
| Fields, log, charts | white, sunken |
| Text | Arial or Helvetica 14px, black. The log and command line use Courier New |
| Power | `#a00000`. Torque: `#0a2a8a`. Errors: `#a00000` |
| Viewport | black, or the backdrop in `RENDER_SPEC.md` for the solid model |

Square corners, no shadows, no gradients, no icons from a modern set, no animation on controls. Buttons are at least 34px high. Bundle nothing that needs the network: the app works offline, so fonts are system fonts.

## Layout

Top to bottom, with 4px gaps:

1. **Title bar.** The app draws its own, with drag, minimise, maximise and close in the same bevelled style. `revlab`, then the engine in words (`2.0 L Inline-4, 86 × 86 mm`), then status at the right.
2. **Menu row.** File, Example engines, Help. At the right: Hold to rev, Sound on or off, **Solve**.
3. **Three columns**, 276px, flexible, 372px. One column under 1100px wide.
4. **Session**, full width: a log and a command line.

### Left: model

A tree with each part and its current value: Block, Piston, Cams, Headers, Turbo, Engine computer. Picking one shows its form below: label, allowed range, number field with − and +, and a one-line note.

| Command | Label | Part | Min | Max | Step | Default |
|---|---|---|---|---|---|---|
| `CYL` | Cylinders | Block | 1 (2 for V and flat) | 12 | 1 (2 for V and flat) | 4 |
| `BORE` | Bore, mm | Block | 60 | 110 | 1 | 86 |
| `STROKE` | Stroke, mm | Block | 55 | 110 | 1 | 86 |
| `CR` | Compression, :1 | Piston | 8 | 14 | 0.1 | 11 |
| `CAM` | Cam profile, % | Cams | 0 | 100 | 1 | 58 |
| `HDR` | Header length, mm | Headers | 350 | 1000 | 10 | 620 |
| `BOOST` | Boost, bar | Turbo | 0 | 1.5 | 0.05 | 0 |
| `IGN` | Ignition advance, deg | Engine computer | −10 | 12 | 1 | 1 |
| `AFR` | Air to fuel | Engine computer | 10.5 | 15 | 0.1 | 12.8 |
| `LIM` | Rev limit, rpm | Engine computer | 5000 | 11000 | 100 | 8400 |

Block also has Inline, V and Flat buttons.

What the simplified controls mean in real physics:
- **Cam profile** blends duration, lift and overlap from a mild street cam (0) to a race cam (100). Write the mapping in `DECISIONS.md`.
- **Ignition advance** is an offset from the solver's own base map.
- **Boost** is the wastegate target. 0 means no turbo fitted.
- **Rod length** and other dimensions follow from bore and stroke unless a preset gives them.

Add under a collapsed "More" button in the matching form, so the first view stays simple: rod length, intake runner length, exhaust valve and intake valve size, separate low and high cams with crossover speed, cam phasing, bank angle, crank type (flat or cross-plane V8), fuel octane, fuel and ignition map tables.

### Centre: viewport

Buttons: **Temperature, Pressure, Velocity, Stress**, and a new fifth one, **Solid model** (see `RENDER_SPEC.md`). At the right: Mesh, and ◄ All cylinders / Cylinder N ►.

- The pixels come from the C++ rasteriser (see `BUILD_PROMPT.md`). Text, legend and triad labels are drawn by the page on top.
- Sections of head, liner, gas, piston, rod and crank for each cylinder, moving at 1/20 speed. V banks are drawn unfolded.
- Nine flat colour bands, never a smooth gradient, one colour per element:
  `#0018ff #0090ff #00e0ff #00f0a0 #10e010 #a8f000 #ffee00 #ff9000 #ff1000`
- Temperature levels, K: 300, 380, 460, 560, 700, 900, 1200, 1600, 2100, 2550. Extend the top if the solution goes higher. Pressure, velocity and stress scale to the solution.
- Velocity is coloured arrows in the gas. Parts without the chosen result are grey `#38424c`.
- Overlay: name and unit, min and max, legend, XYZ triad, rpm, and status at bottom right.
- Mesh shows the real solver mesh, or a stated coarsening of it.

**What is really solved.** Field runs on one cylinder. With All cylinders shown, reuse that solution at each cylinder's own crank angle and print "Cylinder 1 solution, phased". Choosing a cylinder and pressing Solve solves that one. If only the live model has run, colour each gas zone and part with its single solved value and print "Zone averages. Press Solve for fields." Never invent detail.

### Right: results

- Peak hp and lb-ft with the change from the previous solution.
- Power and torque against rpm. The dashed lines are the previous solution.
- Cylinder pressure against crank angle, 0 to 720. The chosen cylinder is red, the others grey, with a live crank cursor.

### Session

Every change made with the mouse is echoed as the command that would do it, so the log is a record that can be replayed. Repeated nudges of one value collapse to one line.

Commands, not case sensitive, separated by comma or space:
- the parameter commands above, such as `BORE,90`
- `LAYOUT,INLINE` / `V` / `FLAT`
- `PLOT,TEMP` / `PRES` / `VEL` / `STRESS` / `SOLID`
- `SOLVE`, `STOP`, `SHARE`, `LOAD`, `CLEAR`, `HELP`

Out of range values are clamped, with a red line saying the range and what was used. Unknown commands get a red line pointing to HELP.

Solve prints a table every 1000 rpm (rpm, lb-ft, hp), then the peaks, then any warnings in red such as knock, compressor surge or valve float. Warnings say where it starts and what to do: `Warning: knock from 3700 rpm. Pull timing or drop boost.`

## Status text

`Solved`, `Model changed. Press Solve.`, `Solving, 4500 rpm`, `Solving fields, 40%`, `Live model coarsened to keep up`, `Could not solve: <reason>`.

## Sharing

The share code extends the prototype's, such as `V12_86x86_cr11_cam58_h620_i1_f12.8_b0_r8400`. Add a version, and put new fields at the end with defaults. File > Copy share code puts it on the clipboard, and `LOAD,<code>` opens one.

The File menu also has New, Open, Save and Save as, using the system's file dialogs. Files are readable JSON with the extension `.revlab`. Closing with unsaved changes asks first.

## Access

Everything works by keyboard. Focus is visible. Charts and viewport have text labels, and the log is readable by a screen reader. With reduced motion set, the idling engine holds still until the user revs it.
