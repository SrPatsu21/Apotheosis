#!/usr/bin/env bash
set -e

# ============================================================
# Build configuration (edit here)
# ============================================================

BUILD_TYPE=Release          # Debug or Release

BUILD_CLIENT=ON             # ON or OFF
BUILD_SERVER=ON
BUILD_MODS=ON

# BVH, chosen separately for each side and structure.
#   WIDTH: branching factor, any integer from 2 to 32
#   SPLIT: MEDIAN (fast to build) or SAH (better traversal)
CLIENT_BLAS_BVH_WIDTH=8
CLIENT_BLAS_BVH_SPLIT=MEDIAN

CLIENT_TLAS_BVH_WIDTH=8
CLIENT_TLAS_BVH_SPLIT=MEDIAN

SERVER_BLAS_BVH_WIDTH=8
SERVER_BLAS_BVH_SPLIT=MEDIAN

SERVER_TLAS_BVH_WIDTH=8
SERVER_TLAS_BVH_SPLIT=MEDIAN

# ============================================================

BUILD_ROOT="${BUILD_ROOT:-/workspace}"
OUT="$BUILD_ROOT/windows-release"

mkdir -p "$OUT"
cd "$OUT"

echo "BVH client BLAS: $CLIENT_BLAS_BVH_WIDTH $CLIENT_BLAS_BVH_SPLIT | client TLAS: $CLIENT_TLAS_BVH_WIDTH $CLIENT_TLAS_BVH_SPLIT"
echo "BVH server BLAS: $SERVER_BLAS_BVH_WIDTH $SERVER_BLAS_BVH_SPLIT | server TLAS: $SERVER_TLAS_BVH_WIDTH $SERVER_TLAS_BVH_SPLIT"

# Every value is always passed, so CMakeCache.txt never keeps an old one.
cmake /workspace \
    -DCMAKE_TOOLCHAIN_FILE=/workspace/cmake/toolchain-mingw.cmake \
    -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
    -DBUILD_CLIENT="$BUILD_CLIENT" \
    -DBUILD_SERVER="$BUILD_SERVER" \
    -DBUILD_MODS="$BUILD_MODS" \
    -DCLIENT_BLAS_BVH_WIDTH="$CLIENT_BLAS_BVH_WIDTH" \
    -DCLIENT_BLAS_BVH_SPLIT="$CLIENT_BLAS_BVH_SPLIT" \
    -DCLIENT_TLAS_BVH_WIDTH="$CLIENT_TLAS_BVH_WIDTH" \
    -DCLIENT_TLAS_BVH_SPLIT="$CLIENT_TLAS_BVH_SPLIT" \
    -DSERVER_BLAS_BVH_WIDTH="$SERVER_BLAS_BVH_WIDTH" \
    -DSERVER_BLAS_BVH_SPLIT="$SERVER_BLAS_BVH_SPLIT" \
    -DSERVER_TLAS_BVH_WIDTH="$SERVER_TLAS_BVH_WIDTH" \
    -DSERVER_TLAS_BVH_SPLIT="$SERVER_TLAS_BVH_SPLIT"

make -j"$(nproc)"

# Copy generated DLLs next to the executable (skip the mods tree)
find "$OUT" -mindepth 2 -type f -iname "*.dll" \
    -not -path "$OUT/mods/*" \
    -exec cp -u {} "$OUT/" \;

# Copy MinGW 64-bit runtime dependency
WINPTHREAD_DLL="/usr/x86_64-w64-mingw32/lib/libwinpthread-1.dll"

if [ -f "$WINPTHREAD_DLL" ]; then
    cp -u "$WINPTHREAD_DLL" "$OUT/"
else
    echo "ERROR: 64-bit libwinpthread-1.dll not found"
    exit 1
fi