# Decisions

- **CMake in `.toolchain/`.** This machine had no CMake, and system packages are the user's to install. `check.sh` uses `cmake` from PATH, then `$CMAKE`, then a git-ignored copy in `.toolchain/cmake`.
- **Own test printer instead of a test library.** `check.sh` must print the measured value and the limit on each line. 90 lines in `tests/core` do exactly that.
- **WebDriver without a runner package.** `tests/app/driver.mjs` speaks the protocol to `WebKitWebDriver` directly. `tauri-driver` only renames one capability on Linux, so it isn't needed.
- **Frames go through `tauri::ipc::Response`.** It measured 2.5 ms per 720 × 540 frame, so no custom protocol was needed.
- **AVX2 and FMA on x86.** The core is built with `-march=x86-64-v3`. The pipe solver depends on it for speed. Machines older than about 2013 won't run it.
- **TypeScript compiler is the only npm package.** It checks and strips types. There is no bundler: the page loads plain modules.
- **Test sound is nearly silent.** App tests play through the real device at 1% volume, because the test machine is somebody's laptop.
- **Equilibrium leaves out NO and N in the tables.** NO forms at a finite rate, so the engine integrates it separately. Oxygen held in NO is taken out of the radical pool by raising the equivalence ratio used for the lookup. The heat taken up by forming NO is not fed back.
- **Residual gas has no radicals.** Exhaust composition is frozen at 1700 K and 5 bar without O, H, OH and HO2. With them, a mixture "ignites" within nanoseconds: the fastest temperature rise is the radicals recombining.
- **"Ignited" means half the equilibrium temperature rise.** That is past any cool flame. A fixed 800 K rise fails for lean, diluted charges that can only rise 750 K.
- **Tables are in the repo** (`data/tables.bin`, 2.4 MB). `revlab-tool tables` makes them again in about 5 minutes on 4 threads.
- **Torque means shaft torque when looking for the best spark.** Chen-Flynn friction grows with peak pressure, so the best spark for the shaft is about a degree later than for the gas.
- **Knock counts from 5% unburned.** If less than that is left when the Livengood-Wu integral reaches one, it is called trace knock and allowed. The last few percent burn in the cool wall layer.
- **Woschni exponent -0.55**, which belongs with the constant 3.26 (Heywood eq. 12.67). Each zone gives heat to the wall it touches, using the flame ball geometry.
- **Pent roof with a matching piston dome.** The dome is whatever leaves the clearance volume the compression ratio asks for, over a 1 mm squish gap.
- **Gas in pipes is three lumps**: air, fuel vapour and burned gas, each with a sixth-degree energy polynomial (worst fit error 0.06%). Energies include formation, so there is no separate heat release term anywhere.
- **Nozzle flow uses the ISO 6358 ellipse** with a small-drop correction instead of powers. It is within 0.2% of exact and several times faster.
