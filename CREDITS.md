# Credits

| What | Where | Licence |
|---|---|---|
| miniaudio 0.11.23, David Reid | `third_party/miniaudio/miniaudio.h`, https://github.com/mackron/miniaudio | public domain or MIT-0 |
| Tauri 2 and the crates it needs | https://github.com/tauri-apps/tauri | MIT or Apache-2.0 |
| tauri-plugin-dialog 2 and rfd (the system's file dialogs) | https://github.com/tauri-apps/plugins-workspace, https://github.com/PolyMeilex/rfd | MIT or Apache-2.0; rfd MIT |
| serde_json | https://github.com/serde-rs/json | MIT or Apache-2.0 |
| TypeScript compiler (build time only) | https://github.com/microsoft/TypeScript | Apache-2.0 |
| WebKitGTK (system library, and `WebKitWebDriver` for tests) | https://webkitgtk.org | LGPL-2.1 and BSD |
| CMake (build tool) | https://cmake.org | BSD-3-Clause |
| Iso-octane mechanism, 143 species | `data/mechanism/`. C. S. Yoo, Z. Luo, T. Lu, H. Kim, J. H. Chen, *Proc. Combust. Inst.* 34(2), 2985-2993, 2013. File from https://github.com/AMReX-Combustion/PelePhysics | see `data/mechanism/LICENSE-PelePhysics.txt` |
| Thermodynamic data for 14 species | `core/src/thermo.cpp`. GRI-Mech 3.0, G. P. Smith et al., http://combustion.berkeley.edu/gri-mech/, as shipped in Cantera 3.2.0 `gri30.yaml` | Cantera: BSD-3-Clause |
| Iso-octane thermodynamic data | A. Burcat, entry X 4/85, as shipped in Cantera 3.2.0 `nasa_gas.yaml` | Cantera: BSD-3-Clause |
| Zeldovich rates | GRI-Mech 3.0 reactions 178 to 180 | cited |
| Equilibrium method | S. Gordon and B. J. McBride, NASA RP-1311, 1994 | cited |
| Stiff integrator method | L. F. Shampine and M. W. Reichelt, *SIAM J. Sci. Comput.* 18(1), 1997 (backward differences with quasi-constant steps) | cited |
| Ray tracing | T. Whitted, *CACM* 23(6), 1980; T. Möller and B. Trumbore, *J. Graphics Tools* 2(1), 1997 | cited |
| Colours of a rendered still | P. Heckbert, *Proc. SIGGRAPH* 1982 (median cut) | cited |
| Reference results | `revlab-pack/reference/`, computed with Cantera 3.2.0, https://cantera.org | BSD-3-Clause (Cantera) |

Inspiration: Ange Yaghi's *Engine Simulator*, https://github.com/ange-yaghi/engine-sim (MIT). No code was copied from it.
