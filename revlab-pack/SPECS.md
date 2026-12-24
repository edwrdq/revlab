# Engine data and sources

Looked up 23 December 2026. "Press" means a Honda or Acura press release. "Estimate" means nobody published it in the sources found: check it, or keep it marked as an estimate.

## Honda K20A2 (2002 Acura RSX Type-S, US): used for calibration

| Item | Value | Source |
|---|---|---|
| Peak power | 200 hp at 7400 rpm, SAE net | Press [1] |
| Peak torque | 142 lb-ft at 6000 rpm | Press [1] |
| Redline | 7900 rpm | Press [1] |
| Compression | 11.0:1 | Press [1] |
| Fuel | Premium unleaded | Press [1] |
| High cam from | 5800 rpm | Press [2] |
| Intake cam phasing | 50 degrees of range | Press [2], given for the i-VTEC engines generally |
| Bore × stroke | 86.0 × 86.0 mm nominal; two enthusiast sites list 85.9 mm stroke | [3], [4] |
| Rod length | 139 mm | Aftermarket replacement rods [5] |
| Block deck height | 212 mm | [4], for K20 generally |
| Valves | intake 35 mm, exhaust 30 mm, two each | [4], for K20 generally |
| Cam lobes, intake / exhaust | 238/240° at 7.36/7.14 mm; 278/280° at 12.42/11.12 mm; 240/242° at 7.82/7.72 mm | [4]. An enthusiast site. The reference lift for the durations isn't stated, so treat durations as advertised, not at 1 mm |
| Firing order | 1-3-4-2 | Normal for an inline-4. [4] prints 1-3-2-4, which a flat-plane inline-4 crank can't run evenly, so it looks like a typo |
| Intake runner, header and exhaust sizes | Unknown | Estimate |

## Honda F20C (2001 to 2002 S2000, US): blind test

| Item | Value | Source |
|---|---|---|
| Peak power | 240 hp at 8300 rpm, SAE net | Press [6], [7] |
| Peak torque | 153 lb-ft at 7500 rpm | Press [6], [7] |
| Redline | 9000 rpm | Press [7] |
| Bore × stroke | 87.0 × 84.0 mm, 1997 cc | Press [6] |
| Compression | 11.0:1 | Press [6] |
| High cam from | 5850 rpm in one place, "around 6000" in another | Press [7] |
| Angle between valves | 51 degrees | Press [7] |
| Intake valve | 36 mm, two | Honda technical paper [8] |
| Rod length | 153 mm | Aftermarket replacement rods [9], and one of two values on Wikipedia [10] |
| Exhaust valve, cam lobes, runner and header sizes | Unknown | Estimate |

Traps:
- Wikipedia also gives 149.65 mm for the rod. That belongs with the longer-stroke F22C1.
- Japanese F20C engines had 11.7:1 compression and more power. Don't mix the two.
- US power figures from 2005 on use a revised SAE procedure (237 hp for the same F20C). Use the original press figures above.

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

## App sources

- Tauri: Linux graphics problems https://v2.tauri.app/develop/debug/linux-graphics/, returning raw bytes and channels https://v2.tauri.app/develop/calling-rust/, WebDriver tests https://v2.tauri.app/develop/tests/webdriver/
- miniaudio: https://github.com/mackron/miniaudio

## Physics sources worth opening

- NASA Glenn thermodynamic coefficients, NASA/TP-2002-211556: https://ntrs.nasa.gov/citations/20020085330
- Iso-octane flame speed over 300 to 950 K and 1 to 120 bar, newer than Metghalchi and Keck: https://par.nsf.gov/servlets/purl/10398261
- Metghalchi and Keck form as used in a commercial solver: https://ansyshelp.ansys.com/public/views/secured/corp/v261/en/cfx_thry/BABDBJDB.html
- Knock with reduced and detailed iso-octane chemistry against engine data, Cowart et al. 1991: https://james-keck-memorial-collection.unibs.it/JCKeck-papers/CowartKeckHeywoodWestbrookPitz-IntlSympCombustionInst-23-1055-1991.pdf
- Douaud and Eyzat constants: https://www.afs.enea.it/project/neptunius/docs/fluent/html/th/node203.htm
- Woschni constants: https://libice-post.readthedocs.io/en/stable/autoapi/libICEpost/src/engineModel/HeatTransferModel/Woschni/index.html
- Chen-Flynn friction with example constants: https://x-engineer.org/mechanical-efficiency-friction-mean-effective-pressure-fmep/
- J. B. Heywood, *Internal Combustion Engine Fundamentals*, for nearly everything else.
