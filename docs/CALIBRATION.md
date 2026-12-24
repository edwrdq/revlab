# Calibration

Six numbers may be calibrated. There is one set for every engine, and none is tied to an engine.

| Constant | Range allowed | Why that range |
|---|---|---|
| Turbulence intensity, times u' in the flame | 0.5 to 2 | u' near top centre is 0.4 to 1.2 mean piston speeds in measured engines (Heywood, *Internal Combustion Engine Fundamentals*, ch. 8.3) |
| Turbulence decay, times the dissipation rate | 0.5 to 2 | order-one constant of the energy cascade |
| Wall heat, times Woschni | 0.8 to 2 | Woschni was fitted to diesels; published multipliers for spark ignition engines run from about 1 to 2 |
| Friction A | 0.2 to 0.6 bar | Chen-Flynn, commonly 0.35 to 0.5 bar |
| Friction C | 0.04 to 0.12 bar/(m/s) | Chen-Flynn, commonly 0.09 |
| Valve discharge, times the lift curve | 0.85 to 1.15 | scatter between published four-valve heads |

## Log

- Before any engine run: all at 1.0 except wall heat 1.3 (a middle value, to be settled on the K20A2). Friction A 0.4 bar and C 0.09 bar/(m/s).
