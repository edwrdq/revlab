# Engine specifications

Values marked **estimate** were chosen by the reasoning beside them, before the first F20C run, and are not tuned. Sources [1] to [10] are listed at the end; they come from `revlab-pack/SPECS.md`.

## Honda K20A2 (2002 Acura RSX Type-S, US)

| Item | Value | Source |
|---|---|---|
| Peak power, torque | 200 hp at 7400 rpm, 142 lb-ft at 6000 rpm, SAE net | [1] |
| Bore × stroke, compression | 86.0 × 86.0 mm, 11.0:1 | [1], [3] |
| Rod length | 139 mm | [5] |
| Valves | 35 and 30 mm, two each | [4] |
| Cam lobes | 238/240° at 7.36/7.14 mm; 278/280° at 12.42/11.12 mm | [4]. Durations taken as advertised |
| High cam from | 5800 rpm | [2] |
| Firing order, crank | 1-3-4-2, pins at 0, 180, 180, 0 | normal for an inline-4 |
| Intake cam centre | 130° after top centre with no advance, 0 to 50° of advance | range [2]. Centre is an **estimate**: puts the usual 100 to 110° centre in the middle of the range |
| Cam advance over speed at full load | 20° at 1500, 35 at 2500, 40 at 4500, 32 at 6000, 25 at 7400, 18 at 8400 rpm | **estimate**: early closing for torque in the middle, later for filling at the top, as such maps are normally shaped |
| Exhaust cam centre | 110° before top centre | **estimate**: usual for four valves with this duration |
| Included valve angle | 50° | **estimate**: near the F20C's published 51° |
| Fuel | 96 RON | premium [1]; US premium of 91 to 93 AKI is about 95 to 98 RON |
| Air to fuel at full load | 12.8 | **estimate**: usual best-power mixture |
| Intake runner with port | 340 mm, 47 mm tapering to 43 mm | **estimate**: 43 mm has the area of two 0.87 × 35 mm throats; 340 mm is a manifold runner of about 240 mm and a 100 mm port |
| Plenum | 3.0 L | **estimate**: 1.5 times displacement |
| Throttle | 62 mm | **estimate** from the common size for this car |
| Inlet duct | 500 mm × 70 mm, one extra velocity head for filter and box | **estimate** |
| Header | 4-2-1, 380 mm with port, 37 to 41 mm, then 350 mm × 47 mm | **estimate**: 37 mm has the area of two 0.87 × 30 mm throats; lengths fit in front of a transverse engine |
| Exhaust | 2.0 m × 54 mm with 2.5 velocity heads for the catalyst and bends,  14 L muffler with 1.5 times the pipe area between its chambers, 500 mm × 54 mm tail | **estimate**: 57 mm tube right through, common for this power |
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
| Exhaust valve | 31 mm, two | **estimate**: 0.86 of the intake valve, the same ratio as the K20A2 |
| Low cams | 240/240° at 8.0/7.7 mm | **estimate**: the K20A2's low cams, a little more lift for the higher speed range |
| High cams | 286/284° at 12.2/11.4 mm | **estimate**: the K20A2's high cams with 8 and 4° more, for a power peak 900 rpm higher |
| Cam centres | intake 108° (low) and 106° (high) after, exhaust 110° before top centre, fixed | **estimate**: no phasing on this engine, usual overlap |
| Intake runner with port | 300 mm, 48 to 44 mm | **estimate**: shorter than the K20A2 for the higher speed; 44 mm has the area of two 0.87 × 36 mm throats |
| Plenum, throttle, duct | 3.0 L, 62 mm, 450 mm × 72 mm | **estimate** |
| Header | 4-2-1, 400 mm with port, 38 to 42 mm, then 350 mm × 48 mm | **estimate**: as the K20A2, scaled with the exhaust valve |
| Exhaust | 2.0 m × 60 mm, 2.5 velocity heads, 18 L muffler with 1.5 times the pipe area between its chambers, 500 mm × 60 mm tail | **estimate**: 63.5 mm tube for 20% more flow |
| Fuel, mixture | 96 RON, 12.8 | as the K20A2 |
| Rotating inertia, reciprocating mass | 0.13 kg m², 0.54 kg per cylinder | **estimate** |

## Other presets

The single, inline-6, flat-4, V8 and V12 are typical engines, not models of a product. Bore, stroke, compression and header length are in their files. Everything else follows from bore, stroke and layout by the rules in `core/src/spec.cpp`, all **estimate**.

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
