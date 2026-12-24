# revlab add-on: rotary engines

Add Wankel engines, 1 to 4 rotors, as a real engine type. Do this after part 1 and before part 2. It follows every rule in `revlab-pack/BUILD_PROMPT.md` and adds to `UI_SPEC.md` and `RENDER_SPEC.md`. Where this file says something different about a rotary, this file wins. Don't edit either folder.

**It has to be a rotary in the equations**: its own geometry, a 1080 degree cycle, ports opened by the rotor, flames in a long moving chamber, leaking apex seals. Relabelled pistons, or the piston solver with a different sound, is a fail.

What carries over unchanged: gas properties, chemistry tables, NO, flame speed, pipes, junctions, dyno, sound path. If one of those needs changing, change it for both engine types and rerun every piston test.

## 1. Geometry

θ is eccentric shaft angle in degrees after the compression top centre of the chamber in question. The rotor turns at θ/3, so one chamber's cycle is 1080° of shaft.

| Quantity | Form |
|---|---|
| Housing | x = e cos 3a + R cos a, y = e sin 3a + R sin a |
| Rotor centre | on a circle of radius e, turning at shaft speed |
| Swept volume of one chamber | V_d = 3√3 e R b |
| Chamber volume | V = V_d/(CR − 1) + (V_d/2)(1 − cos(2θ/3)) |
| Largest apex seal lean | sin φ = 3e/R |
| Rotor flank | the inner envelope of the housing as the rotor turns, found numerically, less a running clearance |

e is eccentricity, R generating radius, b rotor width. Compression ratio is set by the flank recess: a perfect flank on a 13B gives 18.29:1 with 37.9 cc left, so 10:1 needs another 34.9 cc of recess and clearance.

| Centre | θ |
|---|---|
| Compression top | 0 |
| End of expansion | 270 |
| Exhaust to intake top | 540 |
| End of intake | 810 |

The three chambers of one rotor are 360° of shaft apart, so **each rotor fires once per shaft turn**. Rotors are phased 360/N apart: 180 for two, 120 for three, 90 for four.

A 13B is 654 cc × 2 and is sold as 1.3 L. Show it that way. When comparing power per litre with a piston engine, note that it breathes like a 2.6 L four-stroke.

## 2. Physics

**Shaft torque.** Sum of (p − p_case) dV/dθ over all chambers. The rotor's centre moves at constant speed on a circle, so there is no reciprocating inertia torque. Don't add one.

**Ports.** Openings are uncovered by the rotor, not by valves:
- **Side port:** the rotor's flat face and flank edge sweep across a shape in the side plate. Opens gradually.
- **Peripheral port:** the apex seal sweeps across an opening in the housing. Opens fast. As the seal crosses it, both neighbouring chambers connect to the port, so gas can pass between them.
- **Bridge port:** a side port with an extra opening that starts earlier.

Compute open area against θ from port shape and rotor position, scaled so opening angle, closing angle and full area match the engine file. Timing convention: intake ATDC and exhaust closing are measured from θ = 540, intake ABDC from 810, exhaust BBDC from 270. The Renesis exhaust opening at 50° BBDC is θ = 220.

**Leakage.** Orifice flow both ways past each apex seal between neighbouring chambers, plus a smaller path past side and corner seals to the case. All three chambers of a rotor are therefore solved together. NASA's model used 1.7 mm² per apex seal and 0.57 cc of crevice per chamber, and says its leakage is probably high [6].

**Combustion.** Same two zones, chemistry and flame speed. The chamber shape is what differs:
- Slice the chamber along the housing (about 40 slices). Each slice's height comes from housing, flank and recess. Width is b.
- Two spark plugs per rotor, fixed to the **housing**, so the chamber slides past them. Leading fires first, trailing after a split.
- Track two flame fronts along the slices from each plug. Front speed is the turbulent flame speed **plus the gas's own speed** along the slot, which follows from continuity as the slices change volume. Entrained mass uses the real front area, height × b, after the kernels fill the height.
- Near top centre the gas moves strongly toward the leading side, which slows the flame running to the trailing side. Slow late burning and leftover mixture in the trailing corner should appear by themselves.
- Turbulence comes from intake flow and from shear and squish in the slot.

**Wall heat.** Exact areas: housing arc, flank and two side faces. At top centre a 13B has about 310 cm² around 73 cc, about 1.5 times the surface per volume of an 86 × 86 mm piston chamber at 11:1. Use the Woschni form with chamber depth as the length and a gas speed based on rotor surface speed plus the combustion term. The housing's hot side (plugs and exhaust) and cool side (intake) have separate wall temperatures.

**Friction.** Same form as the pistons with its own A and C, using mean apex seal speed instead of mean piston speed.

**Knock.** Same integral on the unburned gas, one per unburned region.

## 3. Engine data

### Renesis 13B-MSP (2004 RX-8, US)

| | High Power | Standard Power | Source |
|---|---|---|---|
| Peak power, SAE net | 238 hp at 8500 rpm | 197 hp at 7200 rpm | [1] |
| Peak torque | 159 lb-ft at 5500 rpm | 164 lb-ft at 5000 rpm | [1] |
| Redline | 9000 rpm | 7500 rpm | [1] |
| Compression | 10.0:1 | 10.0:1 | [1], [2] |
| Intake ports per rotor | 3 | 2 | [2] |
| Primary opens / closes | 3° ATDC / 65° ABDC | 3° / 60° | [2] |
| Secondary | 12° / 36° | 12° / 45° | [2] |
| Auxiliary | 38° / 80° | none | [2] |
| Exhaust opens / closes | 50° BBDC / 3° **before** TDC | 40° / 3° before | [2] |
| Primary area | 10.11 cm² | 9.29 cm² | [3] |
| Secondary area | 7.81 cm² | 8.99 cm² | [3] |
| Auxiliary area | 6.64 cm² | none | [3] |

Both: e = 15 mm, R = 105 mm, b = 80 mm [4], side exhaust. High Power opens its intake stages near 3,500, 5,500, 6,500 and 7,500 rpm in the text of [3]; a figure in the same paper shows 3,750, 5,500, 6,000 and 7,250. Pick one and record it.

### 13B-REW (1993 RX-7, US), for after turbo works

255 hp at 6500 rpm, 217 lb-ft at 5000 rpm, 9.0:1 [5]. Peripheral exhaust. Primary 45° ATDC / 50° ABDC, secondary 32° / 50°, exhaust 75° BBDC / 48° **after** TDC [3], [7]. Primary 6.09 cm², secondary 9.29 cm² [3]. Two sequential turbos, around 10 to 12 psi by an owner's notes [8], not an official figure.

Traps:
- Japanese ratings differ (184 kW and 206 kW in [3]). Use the US figures.
- The online copy of table 1 in [3] is easy to misread by a column. The first engine column is the 13B-REW, and [7] confirms its timings.

**Unknown:** runner and header lengths, exhaust port area (Mazda says about twice the old peripheral port [9]), exact plug positions, recess shape. Write each as an estimate with its reasoning **before the first Standard Power run**, and commit it.

## 4. Stages and tests

Add these to `check.sh` as `R0` to `R4`, each with a `STAGE Rn PASS` line, run between 7 and 8. Two part 1 tests are known failures: stage 5 header length and stage 6 F20C power. Leave them as they are, still reported as FAIL.

### R0: Room for a second engine type
Split "working chamber" (volume, wall areas, cycle length, openings, flame geometry) from the rest, with pistons as the first kind.
- Every piston test gives the same measured values as before the change, to 1e-9 relative, failures included. Print before and after.

### R1: Rotor geometry
- Against `reference/rotary_13b_geometry.csv`: apex positions and rotor centre within 0.01 mm, chamber volume within 0.05%.
- Rotor flank against `reference/rotary_13b_flank.csv`: within 0.05 mm.
- V from the formula matches V measured by integrating the drawn housing and rotor outlines: within 0.2% at every angle.
- All apexes stay on the housing, and the rotor never cuts into it, through a full turn at the extremes of every parameter.
- The three volumes of a rotor sum to the same total at every angle.

### R2: One rotor
- Sealed, no heat loss, motored: matches the variable-property isentrope within 0.5% at every angle.
- Energy closes to 0.1% of fuel energy and mass to 1e-9, summed over all three chambers with leakage on.
- Leakage: with fixed pressures the flow matches the orifice formula within 1%. More seal area lowers torque, and hurts more at 2000 rpm than at 8000.
- Port area starts and ends within 1° of the stated timing. A peripheral port reaches half its area in fewer degrees than a side port of the same area.
- Firing both plugs burns faster than either alone. With one plug, the trailing side finishes last.
- At the same speed, load and mixture, full burn takes longer in shaft degrees than the K20A2, and the fraction of fuel energy lost to walls is higher.

### R3: Dyno
- Rotary-only constants you may calibrate, one set for all rotaries: apex leakage area (0.5 to 2 mm²), wall heat multiplier, turbulence multiplier for the slot, friction A and C. State the range you allow in `docs/CALIBRATION.md` before fitting. The frozen piston constants stay frozen.
- **Renesis High Power, calibrated:** power within 10% of 238 hp and 600 rpm of 8500. Torque within 10% of 159 lb-ft and 1000 rpm of 5500.
- **Renesis Standard Power, blind:** only its ports, areas and redline change. Power within 15% of 197 hp and 900 rpm of 7200. Torque within 15% of 164 lb-ft.
- Brake thermal efficiency at full load 16 to 32%. Exhaust at peak power hotter than the K20A2's.
- Log every Standard Power run. Never tune anything to it.
- **13B-REW, report only:** after stage 9, print its result beside the target. It isn't pass or fail, because its boost and turbo sizes aren't sourced.

### R4: Live and sound
- 1 to 4 rotors rev in the live window, with presets for each.
- The strongest repeating pulse rate is N × rpm/60 for N rotors, within 2% (300 Hz for two rotors at 9000 rpm). When one flank's seals leak more than the others, energy also appears at a third of shaft speed.
- Live torque within 10% of Solve at 5 speeds. Two rotors at 9000 rpm use at most 60% of one core.
- Solved exhaust pressure rises faster at opening with the peripheral port than with the side port, at the same speed and load. The two sound different because of that, with no filter chosen by engine type.
- A bridge or peripheral intake at idle has more residual gas and more cycle-to-cycle variation than the side port. If a lumpy idle appears, it must come from that.
- `tools/wav` writes idle, slow rev, full pull and lift-off for one, two, three and four rotors, and the three port types on two rotors.
- Use the same sound path as the pistons, including the V8 and V12 fixes in `docs/AUDIO.md` if that work is done. Every sound test there also runs on rotaries: four rotors at redline for 10 minutes with zero underruns, no clipping or clicks, and no two cycles exactly alike.

**Stop here.** Write in `PROGRESS.md` how to listen, so the user can hear it before part 2.

## 5. What part 2 must add for rotaries

**Stage 8, tuning.** Leading timing, trailing split, port type, port timing, and staged intake opening speeds replace the cam controls. Knock damage lands on apex seals: leakage area grows, compression drops, and the log says so.

**Stage 9, turbo.** Works on rotaries with no special case. Print the 13B-REW report.

**Stage 10, fields.** A section across the rotor. This one is truly two-dimensional, since depth is constant.
- Mesh each of the three chambers between housing and flank, moving with the rotor. Two spark plugs, ports as openings, leakage at the apexes.
- Metal: heat conduction in housing and rotor, showing the hot and cool sides, then stress in the rotor and eccentric shaft.
- Uniform flow stays uniform to 1e-10 on the moving mesh. Mean pressure when motored is within 3% of the zone model. Mass to 1e-6.

**Stage 11, interface.** Add **Rotary** beside Inline, V and Flat.

| Command | Label | Min | Max | Step | Default |
|---|---|---|---|---|---|
| `ROTORS` | Rotors | 1 | 4 | 1 | 2 |
| `ECC` | Eccentricity, mm | 11 | 17 | 0.5 | 15 |
| `RAD` | Generating radius, mm | 85 | 120 | 1 | 105 |
| `WIDTH` | Rotor width, mm | 50 | 90 | 1 | 80 |
| `CR` | Compression, :1 | 7.5 | 11 | 0.1 | 10 |
| `PORT` | Ports: SIDE, BRIDGE, PERIPHERAL | | | | SIDE |
| `SPLIT` | Trailing split, deg | 0 | 20 | 1 | 10 |

- `LAYOUT,ROTARY` selects it. Keep seal lean at 30° or less, so R must be at least 6e: clamp, and say why in the log. Also clamp compression to what the flank allows.
- The tree reads Block, **Rotor**, **Ports**, Headers, Turbo, Engine computer. The commands for bore, stroke and cam say they don't apply to a rotary.
- The title reads `1.3 L 2-rotor, 654 cc × 2`. Pressure plots run 0 to 1080.
- The section view shows housing, rotor, all three chambers and the eccentric shaft, with "Rotor N" in the stepper.
- Share codes start with `R` and the rotor count, such as `R2_e15_R105_w80_cr10_side_...`. Piston codes stay valid.

**Stage 12, rendered block.** The stack is the look: front cover, side plate, rotor housing, plate, housing, end plate, held by long through bolts. Peanut-shaped bore visible when exploded or cut. Rotors with flank recess, apex, side and corner seals, internal gear, eccentric shaft with offset lobes, fixed gear. Two plugs per rotor on one side, ports on the other or in the plates by port type. Rotor and shaft positions come from the solver.

**Stage 13, presets.** Add Renesis 2-rotor, 13B-REW 2-rotor turbo, 3-rotor 2.0 L and 4-rotor 2.6 L peripheral port. The four-rotor is in the spirit of Mazda's R26B (654 cc × 4, 10:1, about 690 bhp at 9000 rpm by one account [10]). Treat that as interest, not a target.

## Sources

1. Mazda USA, 2004 RX-8 spec sheet: https://news.mazdausa.com/download/RX-8-Spec-Sheet-Final.pdf
2. Mazda RX-8 workshop manual page, port timing: https://www.foxed.ca/rx7manual/2003mazdarx8/esicont/en/srvc/html/BHE010002000T04.html
3. Mazda Technical Review 2003 no. 2 (Japanese), port areas: https://origin.wwwmazdacom.mazda.com/globalassets/en/assets/innovation/technology/gihou/2003/files/2003_no002.pdf
4. Paper with a 13B-MSP geometry table: https://core.ac.uk/download/376906819.pdf
5. 13B versions: https://www.motorreviewer.com/engine.php?engine_id=101 (an enthusiast site)
6. NASA zero-dimensional rotary model, 1992: https://ntrs.nasa.gov/citations/19920011408. For a direct-injected 663 cc engine, so its combustion part doesn't apply here
7. Stock 13B-REW port timing: https://motoiq.com/project-fd-rx7-restomod-part-13-porting-the-13b-rew
8. Owner's notes on boost: https://robrobinette.com/notes_engine.htm
9. Mazda Technical Review 2003 no. 4 (Japanese): https://origin.wwwmazdacom.mazda.com/contentassets/7cb07cf691be433c90d4332fca2694e1/files/2003_no004.pdf
10. https://www.mulsannescorner.com/mazdar26b.html

Worth reading for the model: T. J. Norman, MIT 1983, crevices, leakage and heat transfer in a spark ignition Wankel (https://dspace.mit.edu/handle/1721.1/15696), and G. A. Danieli, MIT 1976, burning rates and measured pressures (https://dspace.mit.edu/handle/1721.1/27485).
