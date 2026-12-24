#!/usr/bin/env bash
# Builds the packages: .deb and AppImage, and a pacman package where makepkg exists.
# Needs the Tauri command line tool once:  cargo install tauri-cli --version "^2" --locked
# The AppImage step downloads linuxdeploy from GitHub on its first run.
set -eu
cd "$(dirname "$0")/.."
JOBS=${JOBS:-4}; [ "$JOBS" -gt 4 ] && JOBS=4
if [ -z "${CMAKE:-}" ]; then
  if command -v cmake >/dev/null; then CMAKE=cmake
  elif [ -x .toolchain/cmake/bin/cmake ]; then CMAKE=$PWD/.toolchain/cmake/bin/cmake
  else echo "CMake is missing. See README.md"; exit 2; fi
fi
export CMAKE
PATH=$PWD/.toolchain/tauri/bin:$PATH
# Error messages of Rust libraries name their source files. Without this they would name your home folder too.
export RUSTFLAGS="${RUSTFLAGS:-} --remap-path-prefix=$HOME=~"
(cd src-tauri && nice -n 19 cargo tauri build --bundles deb,appimage -- -j "$JOBS")
if command -v makepkg >/dev/null; then (cd packaging/arch && nice -n 19 makepkg -f); fi
echo; echo "Packages:"; ls -1 src-tauri/target/release/bundle/deb/*.deb src-tauri/target/release/bundle/appimage/*.AppImage packaging/arch/*.pkg.tar.* 2>/dev/null
