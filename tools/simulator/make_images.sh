#!/usr/bin/env bash
# Build and record the actual sketch. CMake and a C++17 compiler are required.
set -euo pipefail
ROOT="$(cd "$(dirname "$0")/../.." && pwd)"
SIM="$ROOT/tools/simulator"
cmake -S "$SIM" -B "$SIM/build"
cmake --build "$SIM/build" --config Release
ctest --test-dir "$SIM/build" -C Release --output-on-failure
EXE="$SIM/build/slime_sim"
if [ -f "$SIM/build/Release/slime_sim.exe" ]; then EXE="$SIM/build/Release/slime_sim.exe"; fi
"$EXE" "$ROOT/docs/images"
if command -v magick >/dev/null; then
  for png in "$ROOT/docs/images/"*.png; do magick "$png" -define png:compression-level=9 "$png"; done
fi
