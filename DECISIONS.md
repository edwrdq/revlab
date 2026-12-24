# Decisions

- **CMake in `.toolchain/`.** This machine had no CMake, and system packages are the user's to install. `check.sh` uses `cmake` from PATH, then `$CMAKE`, then a git-ignored copy in `.toolchain/cmake`.
- **Own test printer instead of a test library.** `check.sh` must print the measured value and the limit on each line. 90 lines in `tests/core` do exactly that.
- **WebDriver without a runner package.** `tests/app/driver.mjs` speaks the protocol to `WebKitWebDriver` directly. `tauri-driver` only renames one capability on Linux, so it isn't needed.
- **Frames go through `tauri::ipc::Response`.** It measured 2.5 ms per 720 × 540 frame, so no custom protocol was needed.
- **AVX2 and FMA on x86.** The core is built with `-march=x86-64-v3`. The pipe solver depends on it for speed. Machines older than about 2013 won't run it.
- **TypeScript compiler is the only npm package.** It checks and strips types. There is no bundler: the page loads plain modules.
- **Test sound is nearly silent.** App tests play through the real device at 1% volume, because the test machine is somebody's laptop.
