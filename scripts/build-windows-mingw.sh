#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
OUT="$ROOT/bin/windows"
mkdir -p "$OUT" "$ROOT/.toolchain"

LLVM_MINGW_VERSION="${LLVM_MINGW_VERSION:-20251216}"
LLVM_MINGW_DIR="$ROOT/.toolchain/llvm-mingw-${LLVM_MINGW_VERSION}-ucrt-ubuntu-22.04-x86_64"

if [[ ! -d "$LLVM_MINGW_DIR" ]]; then
    ARCHIVE="$ROOT/.toolchain/llvm-mingw.tar.xz"
    if [[ ! -f "$ARCHIVE" ]]; then
        echo "Downloading llvm-mingw ${LLVM_MINGW_VERSION}..."
        curl -fsSL -o "$ARCHIVE" \
            "https://github.com/mstorsjo/llvm-mingw/releases/download/${LLVM_MINGW_VERSION}/llvm-mingw-${LLVM_MINGW_VERSION}-ucrt-ubuntu-22.04-x86_64.tar.xz"
    fi
    tar -xf "$ARCHIVE" -C "$ROOT/.toolchain"
fi

export PATH="$LLVM_MINGW_DIR/bin:$PATH"
CXX=x86_64-w64-mingw32-clang++

COMMON_FLAGS=(
    -std=c++17
    -O2
    -shared
    -D_WINDOWS
    -DUNICODE
    -D_UNICODE
    -DCASE_INSENSITIVE
    -DOUT_PARAMS
    -I"$ROOT/include"
)

SOURCES=(
    "$ROOT/src/Component.cpp"
    "$ROOT/src/FolderSyncAddIn.cpp"
    "$ROOT/src/exports.cpp"
    "$ROOT/src/dllmain.cpp"
)

"$CXX" "${COMMON_FLAGS[@]}" \
    -o "$OUT/FolderSyncAddIn64.dll" \
    "${SOURCES[@]}" \
    "$ROOT/src/addin.def"

echo "Built: $OUT/FolderSyncAddIn64.dll"
