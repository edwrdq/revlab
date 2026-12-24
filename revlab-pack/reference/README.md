# Reference results

Made on 23 December 2026 with Cantera 3.2.0 (Sod: exact Riemann solution). They come from outside this project so its tests can't agree with themselves by accident. Treat them as read-only. The project itself needs no Python.

Air is O2 + 3.76 N2 everywhere. Fuel is iso-octane, C8H18. Pressures are absolute.

| File | Contents |
|---|---|
| `thermo_species.csv` | cp, h and s per mole. h includes the enthalpy of formation at 298.15 K. s is at 1 atm. NASA 7-coefficient data from Cantera's `gri30.yaml`, iso-octane from its `nasa_gas.yaml` |
| `equilibrium_isooctane_air.csv` | Equilibrium after constant pressure (HP) and constant volume (UV) burning. Species allowed: iso-octane, H2, H, O, O2, OH, H2O, CO, CO2, N2, NO, N, Ar, HO2, CH4 |
| `isentropic_compression.csv` | Frozen composition, real cp(T), from 300 K and 1 bar |
| `ignition_delay_isooctane_air.csv` | Constant-volume adiabatic reactor with `../mechanism/isooctane_sk143.yaml`. Delay is the time of the fastest temperature rise. The last two columns are 20 ms after ignition, with no nitrogen chemistry |
| `thermal_no.csv` | NO at fixed temperature and 40 bar. Starts from burned iso-octane gas at equilibrium with every nitrogen species except N2 removed. "Zeldovich only" has GRI-Mech 3.0 C/H/O chemistry plus the three Zeldovich steps. "Full" has all of GRI-Mech 3.0. The equilibrium column is before that removal, over all GRI species |
| `laminar_flame_speed.csv` | Freely propagating 1D flames with the same mechanism, mixture-averaged transport, about 170 grid points. Expect a few percent of grid error |
| `sod_exact_t0.2.csv` | γ = 1.4, left (1, 0, 1), right (0.125, 0, 0.1), wall-free tube 0 to 1, split at 0.5. Star pressure 0.30313, velocity 0.92745 |

These are model results, not measurements. The mechanism has its own error against experiments.
