# Breathing data for the F20C and K20A2

Which inputs that move air are measured, which are guesses, what better data exists, and what it does to the results. Parts B and C, with every chosen value, were committed **before** any run with those values.

Rules: stock parts only. Forum posts are weak evidence. A value comes from its source, not from its effect on power. What has no good source stays an estimate. Physics, solver constants, targets and limits don't change.

## B. Audit

**S** has a source, **W** has only weak sources (forums, shops), **E** is an estimate. "Effect" is the change of power when the input goes to the low and to the high end of a range written down before the run, all else unchanged: K20A2 at 7400 rpm, F20C at 8300. The state is the one before this study.

### Ranked by effect

| K20A2 input, range | Effect | | F20C input, range | Effect | |
|---|---|---|---|---|---|
| Exhaust pipe and tail bore, ±5 mm | -3.8 / +1.7% | E | Header secondary length, ±150 mm | +0.9 / -3.2% | E |
| Runner length, ±60 mm | -2.8 / -1.9% | E | Header primary length, ±120 mm | +1.0 / -2.9% | E |
| Header primary length, ±120 mm | -2.8 / -1.0% | E | Header secondary bore, ±4 mm | -2.3 / +1.5% | E |
| Runner bore, ±3 mm | -2.4 / +0.1% | E | Runner bore, ±3 mm | -2.2 / +0.5% | E |
| Header secondary length, ±150 mm | -1.9 / -1.1% | E | Intake valve, ±1 mm | -1.7 / +1.5% | S |
| Intake valve, ±1 mm | -1.8 / +1.5% | W | Exhaust pipe and tail bore, ±5 mm | -1.6 / +0.9% | E |
| Catalyst and bends, 1.5 / 4 velocity heads | +0.7 / -1.4% | E | High cam, exhaust centre, ±6° | +0.7 / -1.4% | E |
| High cam, intake centre, ±6° | -1.2 / +0.1% | E | High cam, intake centre, ±6° | -1.3 / +0.4% | E |
| Header secondary bore, ±4 mm | -1.0 / -1.2% | E | Runner length, ±60 mm | -1.2 / -0.8% | E |
| High cam, intake duration, ±10° | -1.1 / +0.5% | W | Header primary bore, ±3 mm | +0.7 / -1.2% | E |
| High cam, exhaust centre, ±6° | +0.3 / -1.1% | E | High cam, exhaust duration, ±10° | -1.1 / +1.0% | E |
| Filter and box, 0.5 / 2 velocity heads | +0.4 / -1.0% | E | Filter and box, 0.5 / 2 velocity heads | +0.5 / -1.1% | E |
| Mixture, 12.2 / 13.4 | -1.0 / +0.7% | E | Mixture, 12.2 / 13.4 | -1.1 / +0.9% | E |
| Inlet duct length, ±200 mm | +0.1 / -0.9% | E | Throttle, ±4 mm | -1.0 / +0.6% | E |
| Header primary bore, ±3 mm | +0.6 / -0.8% | E | Exhaust valve, ±1 mm | -0.8 / +0.5% | E |
| Throttle, ±4 mm | -0.7 / +0.4% | E | Inlet duct bore, ±8 mm | -0.8 / +0.4% | E |
| Inlet duct bore, ±8 mm | -0.7 / +0.3% | E | Catalyst and bends, 1.5 / 4 velocity heads | +0.4 / -0.8% | E |
| Compression, ±0.3 | -0.7 / +0.5% | S | High cam, intake duration, ±10° | -0.7 / +0.3% | E |
| High cam, exhaust duration, ±10° | -0.7 / +0.2% | W | Compression, ±0.3 | -0.6 / +0.6% | S |
| Exhaust valve, ±1 mm | -0.6 / +0.3% | W | High cam, intake lift, ±0.5 mm | -0.5 / +0.5% | E |
| High cam, intake lift, ±0.5 mm | -0.6 / +0.4% | W | Collector, 0.2 / 0.7 L | -0.4 / +0.1% | E |
| Collector, 0.2 / 0.7 L | -0.5 / +0.4% | E | High cam, exhaust lift, ±0.5 mm | up to 0.3% | E |
| High cam, exhaust lift, ±0.5 mm | -0.3 / +0.2% | W | Plenum, 2 / 5 L | up to 0.3% | E |
| Valve angle, plenum, rod, muffler volume | up to 0.3% | E, E, S, E | Valve angle, rod, muffler volume, duct length | up to 0.3% | S, S, E, E |

Two more are constants of the solver, the same for every engine, so they are not input data and don't change here:

| Constant | K20A2 | F20C | Where it comes from |
|---|---|---|---|
| Valve discharge, × 0.95 / × 1.05 | -2.4 / +2.0% | -2.6 / +2.3% | general flow law, factor 0.96 fitted on the K20A2 |
| Friction growing with speed, ∓ 0.01 bar s/m | +1.9 / -1.9% | +2.2 / -2.2% | fitted on the K20A2 |

**No single input moves the power by more than about 4%.** The F20C is 17% short of its target, so no one wrong number explains the gap.

The low cams, the high cam's switch point (S, both engines) and the cam advance map of the K20A2 (E; its 50° range is S) act below or beside the target speed. The engine file has no flow table: flow through the valves follows from valve size and lift.

## C. What was found

### Sources

| | Source | Weight |
|---|---|---|
| H1 | Honda R&D Technical Review 11-1 (1999), the F20C as sold in Japan, 250 PS: https://global.honda/jp/technical-review/PDF/011-1/011-1_29.pdf | maker |
| H2 | FIA homologation form N/A-5646, Honda Civic Type R EP3: https://historicdb.fia.com/sites/default/files/car_attachment/1601041801/homologation_form_number_5646_group_n.pdf . The base form is the Japanese 11.7:1 engine. Extensions 01/01 VP and 04/02 VP describe the 11.0:1 engine for Europe, sold as K20A2 with the same rated power as in the RSX Type S | maker, stamped by the FIA |
| H3 | Bore pitch: https://www.motor-car.net/honda-engines/item/27856-honda-k-20-type-engine says the K20 "has the same 94mm bore pitch as the F model". Honda itself gives 94 mm for the K engine: https://global.honda/en/about/history-digest/75years-history/chapter3/section2_8/page2.html | maker for the K, weak for the F |
| H4 | Honda's 2001 S2000 powertrain release: https://hondanews.com/en-US/releases/release-5cf69ff7f30a01d81cc648004c34c870-honda-s2000-powertrain | maker |
| F1 | F20C cams: https://www.s2ki.com/forums/s2000-modifications-parts-193/oem-ap1-2-cam-duration-lift-831629/ and https://www.s2ki.com/forums/s2000-naturally-aspirated-forum-213/does-anyone-know-valve-timing-events-1139949/ | weak, perhaps one card copied twice |
| F2 | S2000 pipes: https://www.s2ki.com/forums/s2000-naturally-aspirated-forum-213/donut-gasket-inside-diameter-1178771/ , https://www.s2ki.com/forums/s2000-modifications-parts-193/header-hfc-piping-size-question-1207231/ , https://www.s2ki.com/forums/jdm-tuning-148/official-aftermarket-header-discussion-445570/ | weak, one owner measured |
| F3 | RSX Type S pipes: https://honda-tech.com/forums/acura-rsx-dc5-honda-civic-ep3-32/rsx-s-stock-piping-size-866225/ , https://honda-tech.com/forums/acura-rsx-dc5-honda-civic-ep3-32/exhaust-diameter-jdm-ep3-3090381/ | weak |
| F4 | S2000 throttle: https://www.s2000.com/forums/engine-tech-drivetrain/5528-throttle-body-question.html | weak |
| F5 | S2000 manifold runner: http://racings2000.blogspot.com/2021/02/pracworks-carbon-intake-manifold-review.html | weak |

Pages that refuse automated readers (k20a.org, clubrsx.com, urgedesigns.com) were not read around. The last says it cut a stock S2000 header open and measured it, so it may hold the missing header lengths.

### Valve flow, for comparison only

H1, figure 16: effective open area of both intake valves of the F20C, read off the plot. Bench pressure not stated.

| Lift, mm | 3 | 4 | 5 | 7 | 8 | 9 | 10 | 11 | 11.8 |
|---|---|---|---|---|---|---|---|---|---|
| Honda, cm² | 4.70 | 6.15 | 7.52 | 9.91 | 10.93 | 11.83 | 12.57 | 13.13 | 13.42 |

The solver's law with its constant 0.96 gives 4.41, 5.83, 7.15, 9.30, 10.07, 10.64, 11.06, 11.35 and 11.52 cm². So **the model's F20C head flows 6% too little at 3 mm of lift, 12% at 10 mm and 14% at 11.8 mm.** The law and its constant are physics shared by every engine, so this study doesn't touch them. Part D has a what-if run.

Forum bench figures, at 28 inches of water and 12.7 mm lift: K20A head 270 to 315 cfm, F20C 310 to 320. Too scattered to use.

### K20A2: values chosen

| Input | Before | Chosen | Source and reasoning |
|---|---|---|---|
| High cam, intake | 278°, 12.42 mm | **294°, 11.7 mm** | H2: lift table every 15° of cam, ±0.2 mm, and valve lift of 11.7 ±0.2 with 0.23 mm clearance. See "From cam table to lobe" |
| High cam, exhaust | 280°, 11.12 mm | **291°, 10.4 mm** | H2, clearance 0.27 mm |
| Low cam, intake | 238°, 7.36 mm | **243°, 6.95 mm** | H2: mean of the two lobes, 7.0 and 6.9 mm |
| Low cam, exhaust | 240°, 7.14 mm | **249°, 6.85 mm** | H2: mean of 7.0 and 6.7 mm |
| Valve angle | 50° | **51°** | H2: 26 + 25° |
| Valves | 35 and 30 mm | same, now **S** | H2: at most 35.2 and 30.2 mm |
| Throttle | 62 mm | same, now **S** | H2: 62.0 ±0.25 mm |
| Compression | 11.0 | same, **S** | H2: 11.0, chamber 50 cm³ |
| Runner bore | 47 to 43 mm | **45.3 to 44.6 mm** | H2 drawings: 46.4 mm at the head's face, 45.0 at the manifold's (equal area, without the notch for the injector). Straight taper closest to: 246 mm at 45.0, then 94 mm of port from 46.4 to 43, two throats |
| Header primary bore | 37 to 41 mm | **38.5 to 41.5 mm** | H2: the port is 39.9 mm at the head's face and 89 mm long. The tube after it stays an estimate, 41 mm at its end |
| Exhaust pipe and tail bore | 54 mm | **48 mm** | F3, weak: 1.875 inch inside and 2 inch outside in one thread, 2 inch for 2002 to 2004 in another. Others say 1.75, 2.125 and 2.25 inch. The 54 mm was a guess, so two owners who agree beat it |
| Header primary and secondary length, secondary bore, collector | | same, **E** | none found. H2 shows other headers: Japan 2 outlets of 43 mm, Europe a 4-into-1. A shop page says 14 inch without a method and describes the wrong layout, so it isn't used |
| Runner length | 340 mm | same, **E** | the port's 94 mm is measured, the manifold's 246 is not. H2's photo looks straight into it. One forum post says about 8 inch |
| Plenum, duct, filter, catalyst, muffler, mixture | | same, **E** | none found |
| Cam centres and advance map | | same, **E** | none found. H2 has no timing. Forum tuners report best power near 30° of advance and a maximum of 40 in the stock map; the file has 25 at 7400 rpm and 40 |

That Europe's K20A2 has the same cams as the American one is an assumption: same engine code, same power. Forum figures for the American cams have more lift, 12.3 and 11.0 mm.

### From cam table to lobe

The solver's lobe has two numbers, lift and duration from first to last movement. The table gives cam lift, so it needs a rule, fixed here before any run:

1. Valve lift = cam lift × (valve lift + clearance) / cam nose lift - clearance.
2. The form doesn't say what touched the cam. A flat foot, the usual gauge, reads the cam's support function; the roller of the real rocker follows the offset curve of that. This gives 253° (intake) and 250° (exhaust) at 1 mm valve lift. Owners who measured K20 cams at 1 mm found 254 and 253°. Taking the table as the roller's own path gives 277 and 271°, and a point gauge 297 and 288°, both far from what was measured. So: flat foot, roller of 8 to 10 mm radius, mean of both.
3. The lobe is the solver's curve with the tabulated peak and the duration that fits the whole lift curve best (least squares). It is wider than the real one near the top and narrower at the foot: the real cam has long quiet ramps. Matching only the width at 1 mm would give 310 and 309°. That is run as a check, not used.

### F20C: values chosen

| Input | Before | Chosen | Source and reasoning |
|---|---|---|---|
| High cam, intake | 286°, 12.2 mm, centre 106° | **288°, 12.15 mm, centre 98°** | F1, weak: 247° at 1 mm, 12.15 mm, centre 98°; opens 50° before top and closes 65° after bottom centre, which adds up. Duration + 41°, the difference found above between Honda's K20A lobes at 1 mm and the solver's |
| High cam, exhaust | 284°, 11.4 mm, centre 110° | **284°, 11.1 mm, centre 100°** | F1: 243° at 1 mm, 11.1 mm, centre 100°. One other post has 300/298° and 12.65/11.66 mm without a method |
| Low cams | 240°, 8.0 and 7.7 mm | same, **E** | F1 only says "around 8 mm" |
| Runner length | 300 mm | **306 mm** | H1, figure 18, both views. Scale from the 94 mm bore pitch (H3); with it the port at the flange is 52 mm wide, as in the K20A. 211 and 214 mm from flange to chamber, plus 94 mm of port as drawn for the K20A. F5 says 155 mm without saying where it was measured; Honda's drawing wins |
| Plenum | 3.0 L | **0.80 L** | H1, figure 18: 2.25 L in all after the throttle, less four runners of 212 mm |
| Exhaust pipe bore | 60 mm | **57 mm** | F2, weak: 60 mm outside, measured, 1.5 mm wall. Other posts guess 2 to 2.5 inch |
| Tail bore | 60 mm | same, **E** | the car has two tail pipes and mufflers; sizes after the fork not found |
| Intake valve, exhaust valve | 36 and 31 mm | same, **S** and **W** | H1: 36 mm, exhaust 2 mm more than the F20B's. 31 mm from a spec sheet |
| Throttle | 62 mm | same, **W** | F4: 62 to 63 mm, 62.5 for a later car |
| Header layout | 4-2-1 | same, **S** | H4 |
| Header primary bore | 38 to 42 mm | same, **W** | F2: oval, 44 × 37 mm. That is 40.3 mm round, or 37.3 if measured outside |
| Header lengths, secondary bore, collector | | same, **E** | only "long secondaries". The collector's outlet is 54.6 mm inside, 57 by another owner |
| Runner bore, duct, filter, catalyst, muffler, mixture | | same, **E** | none found. H1: the metal catalyst has 42% less back pressure than a ceramic one, but no figure in bar |

**Friction.** H1, figure 17 has the F20C's friction loss: 10.1 kW at 4000 rpm, 20.3 at 6000, 39.0 at 8000 and 44.1 at 8400. The paper doesn't say if the work of pumping is in it. It is a check for part D, not an input.

### Order of the changes in part D

1. Cams of both engines. 2. Intake and ports: runner, plenum, valve angle, K20A2 header bore. 3. Exhaust pipe bores.

## D. Retest

Full load, 250 rpm steps from 2000 rpm, constants as frozen. Groups add up from top to bottom. The rotaries' data didn't change; they were run again as a check.

| | Power | Torque |
|---|---|---|
| **K20A2**, target | 200 hp at 7400 | 142 lb-ft at 6000 |
| before | 188.5 at 7750 | 136.5 at 6750 |
| 1. cams | 190.0 at 8000 | 137.3 at 2750 |
| 2. ports, valve angle | 188.3 at 7750 | 137.2 at 2750 |
| 3. exhaust pipe 48 mm, **now** | **177.9 at 8000** | **136.5 at 2750** |
| **F20C**, target | 240 hp at 8300 | 153 lb-ft at 7500 |
| before | 198.2 at 8250 | 141.6 at 6250 |
| 1. cams | 197.8 at 8000 | 144.9 at 6250 |
| 2. runner, plenum | 197.1 at 8000 | 143.6 at 6250 |
| 3. exhaust pipe 57 mm, **now** | **195.7 at 8000** | **141.6 at 6250** |
| **Renesis High Power**, target | 238 hp at 8500 | 159 lb-ft at 5500 |
| before and now | 220.3 at 8750 | 141.5 at 5750 |
| **Renesis Standard**, target | 197 hp at 7200 | 164 lb-ft at 5000 |
| before and now | 197.0 at 8000 | 142.9 at 6000 |

**Better data doesn't close the gap; it widens it a little.** All values are kept. What it shows:

- **The K20A2 now fails stage 6**, in three places: power 177.9 (at least 180), power peak at 8000 (at most 7900), torque peak at 2750 (5100 to 6900). The solver's constants were fitted to the old, partly guessed K20A2, so part of its former agreement was the fit making up for wrong data. A new fit is a change of constants and not part of this study.
- **The 48 mm exhaust costs 10 hp and rests on two forum posts.** It is the weakest of the new values and has the largest effect. Without it the K20A2 has 188.3 hp. It was chosen before the run and stays. A caliper on a stock 2002 pipe would settle it.
- **The K20A2's torque peak jumps from 6750 to 2750 rpm** because its curve has two humps, one for each cam. They were nearly level before, 136.2 lb-ft on the low cam and 136.5 on the high one. The new cams make that 137.3 and 134.8, the ports 137.2 and 135.5, and the narrow pipe 136.5 and 126.7.
- **The F20C is not short because of its cams, runner, plenum or pipe.** Those estimates were close, and the four together move it by 1.3%.

### What Honda's measurements say about the model

Two things Honda measured on the F20C can be set beside the model. Both belong to the solver, so neither is changed here.

| | Honda (H1) | Model | |
|---|---|---|---|
| Open area of the intake valves, 10 mm lift | 12.57 cm² | 11.06 | 12% low |
| the same, 11.8 mm | 13.42 cm² | 11.52 | 14% low |
| Friction at 4000 rpm | 1.51 bar | 1.73 | 15% high |
| at 6000 rpm | 2.03 bar | 2.47 | 22% high |
| at 8000 rpm | 2.93 bar | 3.20 | 9% high |

If Honda's friction includes the work of pumping, which the paper doesn't say, the model is further off. As a what-if, outside the repository, with the new data: valve flow × 1.13 for both intake and exhaust, and friction lowered to Honda's at 8000 rpm.

| What-if | K20A2 | F20C |
|---|---|---|
| Honda's valve flow | 185.6 hp at 8250 | 207.0 hp at 8000, 144.6 lb-ft |
| Honda's friction | 182.8 hp at 8000 | 200.5 hp at 8000, 144.1 lb-ft |
| both | 190.9 hp at 8250 | **211.8 hp at 8000, 147.0 lb-ft** |

So **Honda's own flow and friction explain 16 of the 44 missing horsepower of the F20C**, more than all input data together. That would pass its test. It is evidence for a later change of the physics, for all engines at once and with a new fit; it isn't one.

Check of the lobe rule: K20A2 lobes matched at 1 mm of lift (310 and 309°) instead of over the whole curve give 174.1 hp at 8250, so the rule chosen isn't what costs the power.

### Tests that hold old numbers

Stage R0 and one check of stage 16 compare the solver with numbers saved from the old engine files. They now read those files from `data/reference/engines`, with the same saved numbers and limits. So a change of the solver still shows, and a change of the data can't hide one.

### What else the new K20A2 changes

Many tests use the K20A2 as their example engine. With its new data five of them, besides stage 6, miss a limit by a little: stages 7, 8, 9, 12 and 16. Each is explained in `BLOCKED.md`, 9 to 13. Most come from the 48 mm pipe. None had its limit or its engine changed.

## E. Header length

Question: stage 5 wants the torque peak at least 100 rpm lower with a 900 mm header than with 400. It comes 18 rpm higher. Is the wave wrong, or does the test compare two separate humps?

**Neither. The wave is right, and the test reads the same hump twice.** That hump belongs to the intake runner, and the header can't move it. The header has a hump of its own, which moves down by over 2000 rpm, but in the test's engine it is always the lower one, so the test never sees it.

Swept: 400 to 900 mm in steps of 50, speeds in steps of 125 rpm. Full torque curves are in `data/header_sweep/`, one file per engine: `test.csv` (the test's engine: plain 86 × 86 mm inline-4, 330 mm runner, no input data from this study), `test_runner200.csv` (the same with a 200 mm runner), `k20a2.csv` and `f20c.csv` with the new data.

**The test's engine.** The header's gain is the torque at one length less the mean of all eleven lengths; the table has the speed where it is largest below 5500 rpm.

| Header, mm | Peak of the whole curve | Header's gain is largest at | Largest hump under 5000 rpm |
|---|---|---|---|
| 400 | 189.3 N m at 5802 | 5000 rpm, +3.8 N m | 185.6 at 4917 |
| 450 | 188.7 at 5814 | 4750, +4.5 | 186.6 at 4886 |
| 500 | 187.7 at 5842 | 4500, +4.7 | 185.8 at 4877 |
| 550 | 187.3 at 5853 | 4500, +4.8 | 184.4 at 4868 |
| 600 | 189.0 at 5887 | 4125, +5.5 | 182.4 at 4879 |
| 650 | 190.2 at 5875 | 3875, +6.3 | 182.1 at 3797 |
| 700 | 191.0 at 5864 | 3750, +6.2 | 182.4 at 3769 |
| 750 | 191.6 at 5850 | 3750, +5.9 | 182.1 at 3742 |
| 800 | 191.5 at 5830 | 3000, +7.0 | 181.4 at 3726 |
| 850 | 191.2 at 5818 | 2875, +9.9 | 180.1 at 3694 |
| 900 | 191.5 at 5834 | 2750, +14.9 | 179.2 at 2870 |

1. **The wave does what theory says.** Every longer header suits a lower speed, or the same one, from 5000 down to 2750 rpm. A 900 mm header gives 5.6% more torque than a 400 mm one from 2500 to 4500 rpm and 2.3% less from 7000 to 9000. Stage 14 has the travel time of the echo within 7.3% of hand calculation.
2. **The peak stays on one hump.** At all eleven lengths the highest point lies between 5802 and 5887 rpm. It drifts smoothly by 85 rpm, up and back down, with no jump. A runner of 250 against 500 mm moves it by 636 rpm (stage 5).
3. **Why it even creeps up:** the header's next higher resonance passes over that hump. It moves down too: its gain is at 6500 rpm for 600 mm, 5875 to 6125 for 700, 5625 for 800, and 5250 to 6000 for 900. That lifts the hump by 2 to 4 N m and leaves it where it is.
4. **With a short runner the test would pass by far.** At 200 mm the intake's hump is no longer the highest. The peak then goes with the header, step by step: 5043, 4994, 4971, 4266, 4229, 3695, 3584, 3399, 3361, 3351, 3114 rpm. Same solver, same header, 1929 rpm lower.
5. The test's 500 rpm steps are not the reason: on them the change is +18 rpm, on steps of 125 it is +32.

**The two Hondas** show the same, and there two humps do mislead a test that looks at the highest point:

| | 400 mm | 500 | 600 | 700 | 800 | 900 |
|---|---|---|---|---|---|---|
| K20A2, highest point, rpm | 2761 | 2730 | 2716 | 2279 | 2228 | 2730 |
| K20A2, highest hump on the high cam, rpm | 7065 | 6920 | 6655 | 5923 | 5908 | 5919 |
| K20A2, largest gain above 5500, rpm | 8125 | 7375 | 6375 | 5875 | 5875 | none |
| F20C, highest point, rpm | 6163 | 6185 | 6139 | 6148 | 6157 | 6153 |
| F20C, largest gain above 5500, rpm | 7875 | 7250 | 5875 and 9500 | 8250 and 5875 | none | none |

Where two are given they are within 0.4 N m; the higher one is the next resonance coming down. Their high cams start at 5800 and 5850 rpm, so 5900 is the lowest a high-cam hump can go. The K20A2's low cam makes nearly the same torque as its high cam, so its highest point sits at 2200 to 2800 rpm whatever the header does. From 400 to 900 mm both lose 6 to 7% of their torque above 7000 rpm and gain about 1% from 2500 to 4500: again the right way round.

**So the failure says something about the test's engine, not about the header physics.** The test asks for the highest point of the curve, and in that engine it isn't the header's. A test of the header's own gain would ask the question that is meant; stage 14 already has one. This test is unchanged and still fails.
