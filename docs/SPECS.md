# Engine specifications

Values marked **estimate** were chosen by the reasoning beside them, before the first F20C run, and are not tuned. Sources are listed at the end; [1] to [10] come from `revlab-pack/SPECS.md`. The cams, ports, manifold and exhaust pipes of the two Hondas were replaced in December 2026 by the best data found, chosen before any run. `docs/BREATHING_DATA.md` has the reasoning, the old values and the results. **Weak** means forum posts.

## Honda K20A2 (2002 Acura RSX Type-S, US)

| Item | Value | Source |
|---|---|---|
| Peak power, torque | 200 hp at 7400 rpm, 142 lb-ft at 6000 rpm, SAE net | [1] |
| Bore × stroke, compression | 86.0 × 86.0 mm, 11.0:1 | [1], [3] |
| Rod length | 139 mm | [5] |
| Valves | 35 and 30 mm, two each | [4], [11] |
| Cam lobes | 243/249° at 6.95/6.85 mm; 294/291° at 11.7/10.4 mm | [11], fitted to its lift table. The car is the European one with this engine; its lobe heights are those of the US manual within 0.07 mm (`BREATHING_DATA.md`, H) |
| High cam from | 5800 rpm | [2] |
| Firing order, crank | 1-3-4-2, pins at 0, 180, 180, 0 | normal for an inline-4 |
| Intake valve flow | the F20C's curve at 35 mm | [8], another engine; owners' benches of K20A2 heads agree within their scatter |
| Friction | the F20C's curve | [8], **assumed** the same: roller rockers, no balancer, nearly the same stroke |
| Intake cam centre | 130° after top centre with no advance, 0 to 50° of advance | range [2]. Centre is an **estimate**: puts the usual 100 to 110° centre in the middle of the range |
| Cam advance over speed at full load | 20° at 1500, 35 at 2500, 40 at 4500, 32 at 6000, 25 at 7400, 18 at 8400 rpm | **estimate**: early closing for torque in the middle, later for filling at the top, as such maps are normally shaped |
| Exhaust cam centre | 110° before top centre | **estimate**: usual for four valves with this duration |
| Included valve angle | 51° | [11] |
| Fuel | 96 RON | premium [1]; US premium of 91 to 93 AKI is about 95 to 98 RON |
| Air to fuel at full load | 12.8 | **estimate**: usual best-power mixture |
| Intake runner with port | 340 mm, 45.3 mm tapering to 44.6 mm | bore from the port drawings in [11]. Length is an **estimate**: a manifold runner of about 246 mm and the port's 94 mm [11] |
| Plenum | 3.0 L | **estimate**: 1.5 times displacement |
| Throttle | 62 mm | [11] |
| Inlet duct | 500 mm × 70 mm, one extra velocity head for filter and box | **estimate** |
| Header | 4-2-1, 380 mm with port, 38.5 to 41.5 mm, then 350 mm × 47 mm | port side of the bore [11]. The rest is an **estimate**: lengths fit behind a transverse engine |
| Exhaust | 2.0 m × 48 mm with 2.5 velocity heads for the catalyst and bends,  14 L muffler with 1.5 times the pipe area between its chambers, 500 mm × 48 mm tail | bore **unverified** [12], plausible from 44 to 54 mm (`BREATHING_DATA.md`, H and J). The rest is an **estimate** |
| Rotating inertia, reciprocating mass | 0.15 kg m², 0.55 kg per cylinder | **estimate** |

## Honda F20C (2001 to 2002 S2000, US)

| Item | Value | Source |
|---|---|---|
| Peak power, torque | 240 hp at 8300 rpm, 153 lb-ft at 7500 rpm, SAE net | [6], [7] |
| Bore × stroke, compression | 87.0 × 84.0 mm, 11.0:1 | [6] |
| Rod length | 153 mm | [9], [10] |
| Included valve angle | 51° | [7] |
| Intake valve | 36 mm, two | [8] |
| High cam from | 5850 rpm | [7] |
| Intake valve flow | 13.45 cm² for both valves at 11.9 mm; law within 1.3% of the curve | [8], figure 16 |
| Friction | 1.51 bar at 4000, 2.94 at 8000 rpm; law within 0.25 kW from 1500 rpm | [8], figure 17. It doesn't say how it was measured |
| Exhaust valve | 31 mm, two | **weak**, a parts list; [8] says 2 mm more than the F20B's |
| Low cams | 240/240° at 8.0/7.7 mm | **estimate**: the K20A2's low cams, a little more lift for the higher speed range |
| High cams | 288/284° at 12.15/11.1 mm | **weak** [13]: 247/243° at 1 mm of lift |
| Cam centres | high cams: intake 98° after, exhaust 100° before top centre. Low cams: 108 and 110° | high **weak** [13]; low **estimate**. No phasing on this engine |
| Intake runner with port | 306 mm, 48 to 44 mm | length: 212 mm measured in the drawing of [8], and a port as in the K20A. Bore is an **estimate**: 44 mm has the area of two 0.87 × 36 mm throats |
| Plenum | 0.80 L | [8]: 2.25 L after the throttle, less the four runners |
| Throttle, duct | 62 mm, 450 mm × 72 mm | throttle **weak** [14], duct **estimate** |
| Header | 4-2-1, 400 mm with port, 38 to 42 mm, then 350 mm × 48 mm | **estimate**: as the K20A2, scaled with the exhaust valve |
| Exhaust | 2.0 m × 57 mm, 2.5 velocity heads, 18 L muffler with 1.5 times the pipe area between its chambers, 500 mm × 60 mm tail | pipe bore **weak** [15]: 60 mm outside. The rest is an **estimate** |
| Fuel, mixture | 96 RON, 12.8 | as the K20A2 |
| Rotating inertia, reciprocating mass | 0.13 kg m², 0.54 kg per cylinder | **estimate** |

## Other presets

The single, inline-6, flat-4, V8 and V12 are typical engines, not models of a product. Bore, stroke, compression and header length are in their files. Everything else follows from bore, stroke and layout by the rules in `core/src/spec.cpp`, all **estimate**. Their intake flow and friction are those of Honda's F20B in [8]: a measured ordinary four-valve engine, not theirs. Exhaust valve flow of every piston engine is an **estimate**, as is the port flow of the rotaries.

## Sources

1. https://hondanews.com/en-US/releases/release-adb0454bed14c263063cd9004c34c7d6-2002-acura-rsx-and-rsx-type-s-specifications
2. https://hondanews.com/en-US/releases/release-9844933972270c8f8ee047004c34c7b5-2002-acura-rsx-powertrain
3. https://8020automotive.com/honda-k20a2-engine-guide/
4. https://motorreviewer.com/engine.php?engine_id=163
5. https://au.maxpeedingrods.com/product/4pcs-set-connecting-rod-rods-139mm-fit-for-honda-k20-k20a2-k20z1-k20z3-h-beam.html
6. https://hondanews.com/en-US/releases/release-ac6c52b46473ca4f83631d004c34c7ed-2002-honda-s2000-specifications
7. https://hondanews.com/en-US/releases/release-5cf69ff7f30a01d81cc648004c34c870-honda-s2000-powertrain
8. https://global.honda/jp/technical-review/PDF/011-1/011-1_29.pdf
9. https://au.maxpeedingrods.com/product/honda-s2000-ap1-2-0l-f20c-153mm-connecting-rod-high-performance-4340-en24-h-beam-conrod.html
10. https://en.wikipedia.org/wiki/Honda_F20C_engine
11. FIA homologation form N/A-5646, Honda Civic Type R EP3, extension for the 11.0:1 engine: https://historicdb.fia.com/sites/default/files/car_attachment/1601041801/homologation_form_number_5646_group_n.pdf
12. https://honda-tech.com/forums/acura-rsx-dc5-honda-civic-ep3-32/rsx-s-stock-piping-size-866225/ and https://honda-tech.com/forums/acura-rsx-dc5-honda-civic-ep3-32/exhaust-diameter-jdm-ep3-3090381/
13. https://www.s2ki.com/forums/s2000-modifications-parts-193/oem-ap1-2-cam-duration-lift-831629/ and https://www.s2ki.com/forums/s2000-naturally-aspirated-forum-213/does-anyone-know-valve-timing-events-1139949/
14. https://www.s2000.com/forums/engine-tech-drivetrain/5528-throttle-body-question.html
15. https://www.s2ki.com/forums/s2000-naturally-aspirated-forum-213/donut-gasket-inside-diameter-1178771/
