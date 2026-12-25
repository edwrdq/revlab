#!/usr/bin/env bash
# Runs the test suite.
#   ./check.sh          every stage, quick tests
#   ./check.sh 3        stage 3 only
#   ./check.sh R2       a rotary stage, R0 to R4; they run between 7 and 8
#   ./check.sh --long   also the long tests
# One line per test, one line per stage. Exits non-zero on any failure.
# If CMake is not on PATH, set CMAKE to its full path.
set -u
cd "$(dirname "$0")"
LAST_STAGE=16
JOBS=${JOBS:-4}; [ "$JOBS" -gt 4 ] && JOBS=4
long=(); stages=()
for a in "$@"; do
  case $a in
    --long) long=(--long) ;;
    [0-9]|1[0-9]|R[0-4]) stages+=("$a") ;;
    *) echo "usage: ./check.sh [stage] [--long]"; exit 2 ;;
  esac
done
[ ${#stages[@]} -eq 0 ] && mapfile -t stages < <(seq 0 7; printf 'R%s\n' 0 1 2 3 4; seq 8 $LAST_STAGE)
ALL=$((LAST_STAGE + 6))

if [ -z "${CMAKE:-}" ]; then
  if command -v cmake >/dev/null; then CMAKE=cmake
  elif [ -x .toolchain/cmake/bin/cmake ]; then CMAKE=$PWD/.toolchain/cmake/bin/cmake
  else echo "CMake is missing. Arch: sudo pacman -S cmake. Debian or Ubuntu: sudo apt install cmake. Fedora: sudo dnf install cmake"; exit 2; fi
fi
export CMAKE

log=$(mktemp); trap 'rm -f "$log"' EXIT
step() { # name, command...
  local name=$1; shift
  if ! nice -n 19 "$@" >"$log" 2>&1; then echo "BUILD FAILED: $name"; tail -40 "$log"; exit 1; fi
}
step "configure core" "$CMAKE" -S . -B build -DCMAKE_BUILD_TYPE=Release
step "build core" "$CMAKE" --build build -j "$JOBS"
needs_app=0
for s in "${stages[@]}"; do compgen -G "tests/app/stage$s*.mjs" >/dev/null && needs_app=1; done
if [ $needs_app = 1 ]; then
  [ -x ui/node_modules/.bin/tsc ] || step "npm ci" npm --prefix ui ci --no-fund --no-audit
  step "build page" npm --prefix ui run build
  step "build app" cargo build --release -j "$JOBS" --manifest-path src-tauri/Cargo.toml
fi

failures=()
for s in "${stages[@]}"; do
  if [ ! -f "tests/core/stage$s.cpp" ] && ! compgen -G "tests/app/stage$s*.mjs" >/dev/null; then
    echo "STAGE $s NOT BUILT"; failures+=("stage $s not built"); continue
  fi
  echo "stage $s"
  bad=0
  if [ -f "tests/core/stage$s.cpp" ]; then
    # Tests that time the solver need normal priority; they say so by living in stage 7 or R4.
    pre=(nice -n 19); [[ "$s" = 7 || "$s" = R4 ]] && pre=()
    "${pre[@]}" ./build/revlab-tests "$s" "${long[@]}" | tee "$log"
    [ "${PIPESTATUS[0]}" = 0 ] || bad=1
    while IFS= read -r l; do failures+=("stage $s: ${l#  FAIL  }"); done < <(grep '^  FAIL' "$log")
  fi
  for t in tests/app/stage"$s".mjs $([ ${#long[@]} -gt 0 ] && ls tests/app/stage"$s"-long.mjs 2>/dev/null); do
    [ -f "$t" ] || continue
    node "$t" | tee "$log"
    [ "${PIPESTATUS[0]}" = 0 ] || bad=1
    while IFS= read -r l; do failures+=("stage $s: ${l#  FAIL  }"); done < <(grep '^  FAIL' "$log")
  done
  if [ $bad = 0 ]; then echo "STAGE $s PASS"; else echo "STAGE $s FAIL"; failures+=("stage $s"); fi
done
echo
if [ ${#failures[@]} -eq 0 ]; then
  if [ ${#stages[@]} -ge ${ALL:-99} ]; then echo "ALL STAGES PASS"; else echo "REQUESTED STAGES PASS"; fi
  exit 0
fi
echo "FAILURES:"
printf '  %s\n' "${failures[@]}"
exit 1
