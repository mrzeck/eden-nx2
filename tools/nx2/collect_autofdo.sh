#!/usr/bin/env bash
# Collect a low-overhead Linux perf AutoFDO profile for Eden NX2 on any x86-64 CPU.
# Usage:
#   ./tools/nx2/collect_autofdo.sh <path-to-eden-binary-or-AppImage> [duration_sec]
#
# Notes:
# - Uses Intel/AMD LBR branch sampling when supported, falling back to generic cycles:u.
# - Run while actively playing a heavy scene for 60-180 seconds.
set -euo pipefail

BIN="${1:-}"
DURATION="${2:-90}"
OUT_DATA="${AUTOFDO_OUT:-$HOME/eden_autofdo.perf.data}"

if [ -z "$BIN" ]; then
    echo "Usage: $0 <path-to-eden-binary-or-AppImage> [duration_sec]" >&2
    exit 1
fi

if ! command -v perf >/dev/null 2>&1; then
    echo "Error: 'perf' is not installed (install linux-tools / perf package)." >&2
    exit 1
fi

# Prefer branch stack sampling (LBR on Intel / Zen 3+ AMD) for best AutoFDO quality.
if perf record -j any,u -e cycles:u -o /dev/null -- sleep 0.1 >/dev/null 2>&1; then
    PERF_ARGS=(-j any,u -e cycles:u -c 400003)
    echo "[AutoFDO] Using branch-stack (LBR) sampling: ${PERF_ARGS[*]}"
else
    PERF_ARGS=(-e cycles:u -F 999 -g)
    echo "[AutoFDO] LBR unavailable; using fallback sampling: ${PERF_ARGS[*]}"
fi

echo "[AutoFDO] Starting '$BIN' — profiling for ${DURATION}s -> $OUT_DATA"
perf record "${PERF_ARGS[@]}" -o "$OUT_DATA" -- "$BIN" &
PERF_PID=$!
sleep "$DURATION" || true
if kill -0 "$PERF_PID" >/dev/null 2>&1; then
    kill -INT "$PERF_PID" || true
    wait "$PERF_PID" || true
fi

ls -lh "$OUT_DATA"
echo "[AutoFDO] Done. Convert on your build host with llvm-profgen (LLVM 21+):"
echo "  llvm-profgen --perfdata=$OUT_DATA --binary=<unstripped-eden> --output=eden.afdo"
echo "  Then build with: -DCMAKE_C_FLAGS=-fprofile-sample-use=eden.afdo -DCMAKE_CXX_FLAGS=-fprofile-sample-use=eden.afdo"
