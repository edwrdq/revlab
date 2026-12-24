# Solved fields (stage 10)

One chamber, one speed, one cycle, solved after Solve has settled. Code: `core/src/field_gas.*`, `fem.*`, `field_metal.*`. Tests: `tests/core/stage10.cpp`.

## Gas

- **Piston:** a section through the bore axis. The depth at each place is the chord of the bore, so volumes and piston area are the real ones (within 0.09%). Real flow is three-dimensional; a section can show a tumble and the jets past a valve, not a swirl.
- **Rotary:** a section across the rotor, constant depth, for one chamber. The other two chambers are the same one a turn earlier and later. The mesh stops 2 degrees short of each apex, where the slot has no height.
- Compressible flow on a mesh that moves with the metal: finite volumes, HLLC fluxes with a correction for low speed, second order in space and time. Columns much thinner than wide (the squish gap, the ends of the slot) are mixed across, or sound crossing them would set the time step for all.
- **From Solve:** effective valve and port areas, the state of the gas in the port, heat transfer coefficient, turbulence, and the flame speed. The flame is a burned share carried by the flow and burned forward with a gradient law. Its speed is scaled by Solve's flame area over the section's, since a ball looks like a cylinder in a section.
- Fuel spray, swirl and the shape of ports and valve heads are not there. The jets start at the rim of a valve at 45 degrees, an estimate.

### Refinement: K20A2 at 4,000 rpm, full throttle, 4 threads

| Cells | Time steps | Time | Peak pressure | Burned 20 degrees after top centre | Work, compression and expansion | Hottest place of the crown, films not yet matched | Fastest gas on intake |
|---|---|---|---|---|---|---|---|
| 24 × 12 | 32,891 | 1.3 s | 67.1 bar | 0.945 | 636.5 J | 554 K | 156 m/s |
| 48 × 24 | 68,165 | 7.5 s | 69.4 bar | 0.958 | 638.3 J | 554 K | 238 m/s |
| 72 × 36 | 107,807 | 22.5 s | 67.1 bar | 0.950 | 638.8 J | 553 K | 330 m/s |
| 96 × 48 | 148,028 | 53.0 s | 66.5 bar | 0.928 | 637.8 J | 555 K | 396 m/s |

Pressure, work and metal temperatures have settled. **The fastest gas has not:** the jet past the valve is as wide as a few cells, and finer cells make it narrower and faster. Read the arrows for where the gas goes, not for the top speed of a jet.

The app picks the mesh so that a cycle takes about half a minute (`field_mesh`): 48 × 24 at 1,500 rpm, 88 × 44 at 8,000.

This table found a mistake. At first the crevices filled with the pressure of one cell. On fine meshes sound waves made them pump, taking hot gas in and giving cold gas back, and the work fell from 596 J at 48 × 24 to 521 J at 96 × 48. They now follow the mean pressure of the chamber.

### Motored, against the zone model

| Engine | Worst difference in mean pressure at any angle |
|---|---|
| K20A2, 3,000 rpm | 1.2% |
| Renesis, 4,000 rpm | 1.9% |
| K20A2, 7,000 rpm | 6.6%, at valve overlap; under 1% on compression and expansion |
| Peripheral port rotor, 6,000 rpm | 7.4%, at port overlap; under 2% on compression and expansion |

The 3% limit is tested at the first two. **At high speed the overlap goes past it**, and the test doesn't cover that. The gap over the piston is then a few millimetres high with gas rushing through it, its pressure differs from end to end, and one mean pressure stops being the same thing in both models.

## Metal

- Cycle-average heat conduction, then linear elasticity, both on quadrilaterals with eight nodes. Every load is a sum of unit loads solved once.
- **Piston and liner** are round. The two pin bosses become a ring. **The head** is a cone and a deck: no ports, valves, plug hole or jacket. **Rod** and **crank** are flat plates with a thickness; the crank is one throw across the shaft, both webs as one plate, held in its main bearing. Bending along the shaft is not there, so real cranks see more stress than shown.
- **Rotary:** housing with coolant passages between ribs, rotor with hollow flanks, and the lobe of the eccentric shaft. Holes for ports and plugs are left out.
- Loads: gas pressure, inertia, heat expansion. Piston side thrust, bolt preload and press fits are left out.

### Cooling

Coolant and oil are at the temperatures Solve uses. Films started as estimates: coolant 10,000 W/m²K, oil under a piston 1,500, rings 3,000, skirt 500, oil in a rotor 2,500. With those the K20A2 crown came out at 664 K at 8,000 rpm, over the sane range of 480 to 650 K. The cause: the parts resisted heat differently from what Solve had assumed all along (piston 2.6e-4 against 2.0e-4 m²K/W, head 1.1e-4 against 1.6e-4). So the films of piston, head and rotor are now scaled, one factor to a part, until the part has Solve's resistance.

| Part | Factor on its films | Effect at full speed |
|---|---|---|
| Piston | 2.1 | crown 664 to 604 K |
| Head | 0.6 | hottest place 486 to 518 K |
| Rotor | 4.4 | hottest place 680 to 573 K (Renesis, 6,000 rpm) |

A factor of 4.4 means an oil film of 11,000 W/m²K, more than oil thrown about in a rotor is likely to reach. Solve's 3.0e-4 for a rotor is an estimate and may be too low. The housing keeps its film, as Solve's number for it includes the iron side plates: its hottest place is 618 K in the Renesis and 717 K in the 13B-REW, near the plugs. That is hotter than a real aluminium housing should run. Take the pattern of hot and cool sides from it, not the number.
