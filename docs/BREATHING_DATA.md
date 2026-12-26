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

# Second study: measured valve flow and friction

Parts F to J, December 2026, from commit 4fd5ba7. The laws of F and G were fitted to Honda's flow and friction curves only, and committed before any engine was run with them. The curves are in `data/measured/`, read off the vector drawing of H1 (B-spline points, not pixels).

## F. Valve flow

**Do the definitions match?**

| | Honda, fig. 16 | The solver | |
|---|---|---|---|
| Area | "Intake valve effective open area", cm², curves marked ø36 × 2 and ø34 × 2 | loss-free area of all intake valves of a cylinder | the same: both valves together. For one valve 13.4 cm² would be more than the whole head, 10.2 |
| What it is an area of | not said | ideal flow from total pressure through that area | the same as a flow bench: owners' 310 cfm at 28 inches of water and about 12.7 mm (weak) is 13.6 cm² by the ideal flow law, Honda has 13.45 at 11.9 mm |
| Pressure ratio | **not said** | whatever the engine has, up to choking | benches use 1.05 to 1.1. The solver takes the area as constant above that, as before |
| Lift | valve lift, mm, 2 to 12 | valve lift, clearance off | the same |

A bench reading includes the loss in the port. The solver has the port as a pipe, so that loss counts twice: about 1% of the flow for 94 mm at 44 mm bore, by the smooth pipe law. Not corrected.

**The law.** As before two limits, curtain and throat, but with the curve's own numbers: 0.705 of the curtain, 1.13 of the throat, met with the power 2.6. The old law had 0.653 and 0.816 with power 4. Worst error 1.3% over 2.1 to 11.9 mm.

| Lift, mm | 2.1 | 4.2 | 6.3 | 8.4 | 10.5 | 11.9 |
|---|---|---|---|---|---|---|
| F20C measured, cm² | 3.34 | 6.47 | 9.15 | 11.33 | 12.90 | 13.45 |
| old law | 3.10 | 6.10 | 8.64 | 10.32 | 11.21 | 11.54 |
| new law | 3.33 | 6.48 | 9.19 | 11.31 | 12.86 | 13.62 |

**Does it carry over to other valves?** Honda drew the F20B too, 34 mm. The law scaled to 34 mm is 5 to 8% too high at every lift. So the shape carries over and the level doesn't: it belongs to the head. With 0.934 the F20B fits within 1.7%.

**Which engines may use it:**

| Engine | Given | How fair |
|---|---|---|
| F20C | its own curve | measured |
| K20A2 | the F20C's level at its own valve size | supported: at a lift of 0.36 of the valve's diameter five owners' benches put it 1.03 to 1.18 times the old law before its factor, middle 1.11 (weak); the F20C's curve is there at 1.16, inside that range and a little above its middle |
| Single, inline-6, flat-4, V8, V12 | the F20B's level | made-up engines. It is the ordinary one of two measured four-valve heads, no more than that |
| Exhaust valves of all | the old law with 0.96 | **not measured.** Honda shows no exhaust curve, and an intake curve says nothing about flow the other way |
| Rotaries | their own port law | the curve can't apply: no valves |

## G. Friction

**What Honda measured.** Figure 17, "engine friction loss" (機械損失, mechanical loss), kW against speed, 1000 to 8470 rpm for the F20C and to 7380 for the F20B. **The paper doesn't say** whether the engine was fired or motored, whether pumping is in it, which accessories were on, or how warm the oil was. Taken here as: warm oil, full load, no pumping. If it was motored, the load's share is missing and the true loss is up to 0.3 bar higher. If pumping is in it, the true one is lower by about as much or more. The two errors have opposite signs.

**The law.** FMEP = A + B p_max + C Sp + E Sp⁴. B stays Chen and Flynn's 0.005 and takes part of the measured loss for itself, with the solved peak pressure of each speed. The other three are fitted in kW, because the plot can be read equally well everywhere in kW. The usual Sp² can't follow the curve: 0.7 kW off at the top. Sp⁴ was the best of the powers 2, 3 and 4 for both engines, each on its own.

| | A, bar | C, bar s/m | E, bar s⁴/m⁴ | Worst error from 1500 rpm |
|---|---|---|---|---|
| F20C: roller rockers, no balancer | 0.5128 | 0.04966 | 3.436e-6 | 0.25 kW |
| F20B: plain rockers, balancer shafts | 0.3310 | 0.07843 | 4.319e-6 | 0.13 kW |

| Speed | 1500 | 2000 | 3000 | 4000 | 5000 | 6000 | 7000 | 8000 | 8450 |
|---|---|---|---|---|---|---|---|---|---|
| F20C measured, bar | 0.97 | 1.16 | 1.34 | 1.51 | 1.74 | 2.04 | 2.44 | 2.94 | 3.2 |
| error of the law, kW | 0.25 | -0.05 | -0.07 | -0.17 | 0.03 | 0.21 | -0.01 | -0.04 | -0.03 |
| F20B measured, bar | 1.02 | 1.18 | 1.42 | 1.70 | 2.08 | 2.56 | 3.16 | | |

Below 1500 rpm both curves fall away faster than the law, by up to 0.7 kW at 1050 rpm. That is odd for friction, which rises when films break down, so the law doesn't follow it. Only the live engine runs there. Above 8450 rpm the F20C's law is an extrapolation.

**Oil temperature** acts as before, on A + C Sp only. That part is 1.21 bar at 14 m/s, against 1.52 before, so cold oil costs a little less in absolute terms and more as a share.

**Which engines:** F20C its own. K20A2 the F20C's: roller rockers too, no balancer, stroke 86 against 84 mm. Assumed, not measured. The made-up engines the F20B's. Rotaries keep theirs.

**The old constants stay in the code** for engine files that say `"measured": "none"`. Stages R0 and 16 use them to show that the solver itself still gives the old numbers: 4e-12 off, limit 1e-9. The old friction and intake factor no longer act on the presets; the test that they lie in their ranges (stage 6) now says nothing about those three numbers.

## H. K20A2: is the data right for this engine?

**The European cams are the American cams.** The FIA form describes the European engine. The American workshop manual, as quoted by owners and in scanned copies (not seen by me as a page), has the lobe heights of the RSX Type S:

| Lobe height, mm | FIA, Europe, ±0.1 | US manual, 2002 to 2004 |
|---|---|---|
| Intake: primary, middle, secondary | 32.8, 35.6, 32.7 | 32.791, 35.534, 32.678 |
| Exhaust: primary, middle, secondary | 32.8, 34.8, 32.7 | 32.772, 34.768, 32.661 |

All six agree within 0.07 mm. Shops also sell the same two part numbers, 14110-PRB-A02 and 14120-PRB-A01, for the Civic Type R EP3 and list them for the 2003 RSX Type S. So the assumption in part C is now supported.

| Question | Answer | |
|---|---|---|
| Units | the form turns the cam, so 1° there is 2° of crank. Checked again: 253 and 250° of crank at 1 mm valve lift, owners measured 254 and 253 | right |
| Lift | the form's 11.7 and 10.4 mm are valve lifts with 0.23 and 0.27 mm of clearance. US manual: 0.21 to 0.25 and 0.25 to 0.29, so the same middle | right |
| Clearance used twice? | no: it is in the lift, and the solver has none of its own | right |
| Lobe switch | 5800 rpm in Acura's release, and in lists for both cars | right |
| **Cam timing** | **no source.** The form has none; the lobe centres (130° without advance, 110°) and the map of the advance are estimates. The search found lifts and durations only | **estimate** |

**The 48 mm exhaust stays unverified.** Searched: maker's releases, workshop manual, replacement parts, owners.

| Source | Where | Says | Inside, mm |
|---|---|---|---|
| Owner with a ruler, January 2004, US Type S (F3) | middle pipe | about 1 7/8 inch inside | 47.6 |
| the same | flanges: catalyst, middle pipe, rear | 2, 2 1/8, 2 1/4 necking to 2 inch inside | 51 to 54 |
| Forum post | 2002 to 2004, and 2005 | 48 and 54 mm inside | 48, 54 |
| Forum post, from memory | 2002 to 2004, and 2005 to 2006 | 2 and 2.25 inch, not said which side | 48 to 51, 54 to 57 |
| Walker 56163, shops | replacement for the RSX **Base**, not the Type S | 1 3/4 inch inside | 44 |
| FIA form | Europe, front pipe | 75 mm ±5%, a different layout | not comparable |

- Inside or outside: the one measurement says inside. If it were outside, the inside would be about 45 mm.
- Pinched bends: one post says those of the 2005 pipe "get tiny". Nobody measured one, so the size of the effect is unknown. The side runs treat it as a pipe loss of 4 in place of 2.5.
- The best estimate for the 2002 to 2004 car stays 48 mm. Plausible: **44 to 54 mm**. Results are given for the whole range.

Pages: [ruler measurement](https://honda-tech.com/forums/acura-rsx-dc5-honda-civic-ep3-32/type-s-stock-exhaust-diameter-measured-727587/), [2 and 2.25 inch](https://honda-tech.com/forums/acura-rsx-dc5-honda-civic-ep3-32/exhaust-diameter-jdm-ep3-3090381/), [Walker 56163](https://www.carid.com/walker/product-mpn-56163.html), [lobe heights](https://www.k20a.org/threads/honda-oem-k20a2-k20a3-standards-service-limits-k20a-r-k20a-eco-adjusting-in-progress.228599/) (search excerpt), [cams for the EP3](https://www.tegiwa.com/products/genuine-honda-camshafts-k-series-k20a2-civic-type-r-ep3-01-05), [cams for the RSX](https://estore.honda.com/acura/parts/view-acura-parts-catalog-detail.asp?m=2003-rsx-3-type-s-6mt&b=E++1101).

**Side runs, listed before any was run.** Speeds 2000 to 8500 in steps of 250. None changes the engine file, whatever it shows.

1. With the laws of before: the present data; then with one group undone at a time: cams, ports with valve angle, exhaust.
2. With the measured laws: the same four, then flow undone, friction undone.
3. With the measured laws: pipe and tail 44, 51, 54 and 57 mm; 48 mm with the pinched loss; intake centre 10° earlier and later.

## I. A test of the header's own boost

Stage 5's header test stays, with its result. The new one, in stage 14, uses the same engine and takes away what isn't the header's: the torque of an engine with 5 and 6 m headers, whose echo comes too late to matter.

The hand calculation, made before the first run. The blowdown's crest leaves the valve near 530° and returns as suction. At 4000 rpm the first return is far too early for the overlap, whose middle is at 719°. The suction goes round once more and returns a second time. rpm = (719° - departure) / 6 / (first trip through the moving gas + 2 × 2L/c):

| Header, mm | 400 | 500 | 600 | 700 | 800 | 900 |
|---|---|---|---|---|---|---|
| First trip, ms | 1.87 | 2.39 | 2.79 | 3.29 | 3.49 | 3.97 |
| 2L/c, ms | 1.19 | 1.53 | 1.84 | 2.18 | 2.52 | 2.84 |
| Tuned speed by hand, rpm | 7364 | 5761 | 4759 | 4048 | 3660 | 3170 |

Limits: every step lower by at least 125 rpm, the grid (hand: 388 or more); a whole fall of at least half of hand's 4194 rpm; each speed within 25% of hand, from 10% for the time of the echo and 13% for the width of the overlap. I knew the sweep of part E when I set them: there the gain, measured differently, peaked from 5000 down to 2750 rpm. By that the 400 mm header may miss the 25%. The limit comes from the calculation and stays.

**First run, failed, and a fault in the test.** With 5 and 6 m headers as the reference the humps were at 5238, 4286, 4214, 3770, 3742 and 2896 rpm. Smallest step 27 rpm (limit 125), whole fall 56% of hand (limit 50), worst speed 29% off (limit 25). But the two reference engines differed by up to 21.6 N m, more than the gain being measured. Runs of 3 to 12 m, reference only, show why: no length is free of echoes, each has late ones of about ±10 N m at speeds of its own. The test now subtracts the mean of eight lengths, 5 to 12 m. This was changed after seeing the failure, but for a reason that doesn't depend on it, and it was committed before its first run. Limits, engine and choice of hump are the same.

**Result with the sound reference**, known to 1.3 N m:

| Header, mm | 400 | 500 | 600 | 700 | 800 | 900 |
|---|---|---|---|---|---|---|
| Boost by hand, rpm | 7364 | 5761 | 4759 | 4048 | 3660 | 3170 |
| Boost in the solver, rpm | 5008 | 4454 | 4124 | 3867 | 3745 | 2809 |
| its size, N m | +10.3 | +11.8 | +12.2 | +12.7 | +10.1 | +9.4 |

| Check | Measured | Limit | |
|---|---|---|---|
| Smallest step | 122 rpm lower | at least 125 | **fails, by 3 rpm** |
| Whole fall, share of hand's | 52% | at least 50% | passes |
| Worst speed against hand | 32% off, at 400 mm; 23% at 500, 13% or less from 600 up | at most 25% | **fails** |

**The header's boost does fall as the header gets longer, at every step, by 2199 rpm in all.** From 600 mm up it lies within 13% of the hand calculation. For short headers the calculation is too high: it treats the pulse as a sharp crest and the overlap as an instant, and at 400 mm the echo takes less time than the blowdown lasts. So the two misses say that hand calculation and solver agree on direction, not closely on speed. Both limits stay, and the test stays failing.

## J. Results

### Before and after

Full load, 250 rpm steps. Before: 4fd5ba7. The only change is the measured flow and friction of F and G. No input value and no constant was fitted to power or torque.

| | Before | After | Target |
|---|---|---|---|
| **K20A2** power | 177.9 hp at 8000 | **187.7 at 7500** | 200 at 7400 |
| torque | 136.5 lb-ft at 2750 | **137.6 at 2750** | 142 at 6000 |
| **F20C** power | 195.7 at 8000 | **209.7 at 8000** | 240 at 8300 |
| torque | 141.6 at 6250 | **150.0 at 6250** | 153 at 7500 |
| **Renesis High Power** power | 220.3 at 8750 | 220.3 at 8750 | 238 at 8500 |
| torque | 141.5 at 5750 | 141.5 at 5750 | 159 at 5500 |
| **Renesis Standard** power | 197.0 at 8000 | 197.0 at 8000 | 197 at 7200 |
| torque | 142.9 at 6000 | 142.9 at 6000 | 164 at 5000 |

- **The F20C now passes its blind power test**: 209.7 against 204. It is still blind in power and torque; its flow and friction curves are now an input. It is still 13% short of the real engine.
- **The K20A2 passes in power and its speed.** It still fails in the speed of peak torque.
- The rotaries have neither valves nor this friction law, so nothing changes.

What each law does alone, in hp and lb-ft against the present result:

| Undone | K20A2 | F20C |
|---|---|---|
| none | 187.7 at 7500, 137.6 at 2750 | 209.7, 150.0 |
| flow | 182.3 at 7750, 137.5 at 2750 | 200.5, 146.5 |
| friction | 183.3 at 8000, 136.7 at 2750 | 205.0, 145.1 |
| both | 177.9 at 8000, 136.5 at 2750 | 195.7, 141.6 |

### Why the K20A2's torque peaks at 2750 rpm

Full curves: `data/side_runs/`. One group undone at a time, from the present data:

| Undone | Old laws: low cam's hump | high cam's hump | Measured laws: low cam's hump | high cam's hump | Power, measured laws |
|---|---|---|---|---|---|
| none | **136.5 at 2750** | 126.7 at 7000 | **137.6 at 2750** | 136.9 at 7000 | 187.7 |
| cams | **135.7** at 2750 | 129.1 at 6750 | 137.1 at 2750 | **139.7 at 6750** | 188.9 |
| ports, valve angle | **136.5** at 2750 | 125.8 at 7250 | **137.8** at 2750 | 135.5 at 7000 | 189.8 |
| 48 mm exhaust (back to 54) | **137.2** at 2750 | 135.5 at 6750 | 138.3 at 2750 | **146.0 at 7000** | 199.0 |

The low cam's hump hardly moves in any run, 135.7 to 138.3. **The torque peak "moved" because the high cam's hump sank below it.** The 48 mm pipe did most of that: 9 lb-ft both times. The cams took 2 to 3, the ports nothing. With the old laws no single group brings the peak back; it took cams and pipe together. With the measured laws either one does, and the two humps are now only 0.7 lb-ft apart.

A real K20A2 has 142 at 6000 rpm. The model's high-cam hump sits 750 to 1250 rpm too high in every run, whatever the pipe. So even the 54 mm pipe wouldn't pass the test, whose limit is 6900. What sets that speed are lengths and cam timing, both still estimates.

### The K20A2 with the exhaust anywhere in its plausible range

| Pipe and tail, inside | Power | Low cam's hump | High cam's hump |
|---|---|---|---|
| 44 mm | 173.8 at 7500 | 136.4 at 2750 | 127.4 at 6750 |
| **48 mm, used, unverified** | **187.7 at 7500** | **137.6 at 2750** | **136.9 at 7000** |
| 48 mm, pinched bends as loss 4 | 181.5 at 7500 | 137.0 at 2750 | 132.2 at 7000 |
| 51 mm | 195.0 at 7500 | 138.0 at 2750 | 142.7 at 7000 |
| 54 mm | 199.0 at 7500 | 138.3 at 2750 | 146.0 at 7000 |
| 57 mm | 201.4 at 7500 | 138.5 at 2750 | 148.4 at 7000 |

**So the K20A2 makes 174 to 199 hp and 136 to 146 lb-ft, depending on a pipe nobody has measured with a caliper.** 54 mm would look best against the target. That is no evidence for it, and the file keeps 48.

Cam timing, the other thing without a source: intake 10° earlier gives 182.2 hp at 7250, 10° later 189.2 at 8000. There the low cam's hump falls to 136.6 at 4750 and the high one has 136.5.

### What is left for the F20C

Short by 30.3 hp. Each line is one change by a plausible or round amount, for ranking only; none is used. Curves: `data/side_runs/f20c_rank.csv`.

| Change | Power | Torque | What is known |
|---|---|---|---|
| Header secondary 1.5 times as long | -8.9 | +2.8 | "long secondaries", no figure |
| **Heat to the walls 20% lower** | **+6.5** | **+4.3** | a calibrated constant, range 1 to 2 |
| Header primary 25% longer | -5.6 | +1.9 | estimate |
| Intake cam 10° earlier | -5.1 | +1.2 | one weak source |
| Friction 10% lower | +4.5 | +2.0 | measured, but not how (part G) |
| Exhaust valves flow 16% more, as the intake's do | +3.3 | +0.3 | **not measured** |
| Exhaust pipe and tail 63 mm | +2.9 | +2.7 | 57 mm, one owner |
| Intake flow 5% higher | +2.8 | +0.6 | measured, 1.3% off at worst |
| No loss in filter and duct | +2.5 | +1.1 | estimate |
| Header 2 mm wider | -2.2 | 0 | one owner |
| Catalyst and muffler loss 1.5 in place of 2.5 | +1.6 | +1.6 | Honda: 42% less than a ceramic one |
| Throttle 66 mm | +1.5 | +0.6 | 62 to 63 mm, weak |
| Intake cam 10° later | +0.4 | -4.2 | |
| Header primary 25% shorter | -0.2 | -7.5 | estimate |
| 100 octane | 0 | 0 | knock doesn't limit it at full power |

**No single thing explains it.** All gains added up come to 26 hp, short of the 30, and they wouldn't add up fully. The largest is heat to the walls. That constant is one of the six fitted to the K20A2, when valve flow and friction were still wrong, so it may have been compensating. A measured heat balance is the evidence to look for. After it: the way friction was measured, and flow of the exhaust valves.

### Measured, and still estimated

| | F20C | K20A2 | Made-up engines |
|---|---|---|---|
| Intake valve flow | **measured** | level taken from the F20C, supported by weak benches | F20B's level |
| Friction | **measured**, method not stated | taken from the F20C | F20B's |
| Lobes | weak, one owner's cam card | **maker's data**, now shown to be the American cams too | made up |
| Cam timing, advance | weak | **estimate** | made up |
| Exhaust pipe | weak, one owner | **unverified**, 44 to 54 mm | made up |
| Header lengths, exhaust valve flow, wall heat | estimate | estimate | made up |

### The six failures of the K20A2, and sound, temperature, speed

| Test | Before | Now | |
|---|---|---|---|
| 6: power; its speed; speed of peak torque | 177.9; 8000; 2750 | 187.7; 7500; 2750 | the first two pass |
| 7: largest sample step | 1.29 | 1.29 | fails, no click |
| 8: earlier cam change, filling | 1.7% | 0.9% | fails; 2.3% with a 54 mm pipe |
| 9: knock at 1.2 bar | no | no | fails; yes with a 54 mm pipe |
| 12: parts that touch, a stretched copy | 1 | 1 | fails, only a drawing |
| 16: knock margin in hot air | 0.90 | 1.03 | passes, just |

- **Live torque** is within 3.2% of Solve on the K20A2 at five speeds.
- **Temperature:** all of stage 16 passes. Cold oil still adds friction, on the measured A + C Sp.
- **V12 at 8400 rpm:** 38 to 39% of real time, as before (37.8).

Each failure is explained in `BLOCKED.md`.


**Full check:** `./check.sh --long` on a fresh clone of c264e16, the last commit that changes code. Of 737 checks 13 fail, in the eleven places listed in `PROGRESS.md`. Every ten-minute sound run has 0 underruns. V12 at 8400 rpm: 38% of real time.
