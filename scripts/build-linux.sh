#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/bin/linux"
mkdir -p "$OUT"

g++ -std=c++17 -fPIC -shared -O2 \
    -DCASE_INSENSITIVE -DOUT_PARAMS -DUNICODE -D_UNICODE \
    -I"$ROOT/include" \
    -o "$OUT/libFolderSyncAddIn.so" \
    "$ROOT/src/Component.cpp" \
    "$ROOT/src/FolderSyncAddIn.cpp" \
    "$ROOT/src/exports.cpp" \
    "$ROOT/src/dllmain.cpp"

echo "Built: $OUT/libFolderSyncAddIn.so"
