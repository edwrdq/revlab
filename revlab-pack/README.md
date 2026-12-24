# revlab build pack

1. Unzip so this folder sits in the root of your repo as `revlab-pack/`, and commit it.
2. Start your CLI agent in the repo root, in a mode where it can run commands without asking each time.
3. Paste the contents of `GOAL_1.txt`. It builds the app shell, the physics and the sound, then stops so you can listen.
4. When you're happy with the sound, paste `GOAL_2.txt`. It builds tuning, turbo, contours, the interface and the rendered block.

Both goals are far under the 4,000 character limit that Claude Code and Codex put on `/goal`. The long instructions are in `BUILD_PROMPT.md`.

If a run stops early, paste the same goal again. It picks up from `PROGRESS.md`.

## Install these first

The agent is told not to install system packages, so do this before you start: git, CMake, a C++20 compiler, Rust (rustup) and Node LTS. On Linux, Tauri also needs:

- **Arch:** `sudo pacman -S --needed webkit2gtk-4.1 base-devel curl wget file openssl appmenu-gtk-module libappindicator-gtk3 librsvg xdotool`
- **Debian or Ubuntu:** `sudo apt install libwebkit2gtk-4.1-dev build-essential curl wget file libxdo-dev libssl-dev libayatana-appindicator3-dev librsvg2-dev`
- **Fedora:** `sudo dnf install webkit2gtk4.1-devel openssl-devel curl wget file libappindicator-gtk3-devel librsvg2-devel libxdo-devel` and `sudo dnf group install c-development`

Lists from https://v2.tauri.app/start/prerequisites, December 2026.
