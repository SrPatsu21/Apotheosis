set -e

BUILD_ROOT="${BUILD_ROOT:-/workspace}"
OUT="$BUILD_ROOT/windows-release"

mkdir -p "$OUT"
cd "$OUT"

cmake /workspace \
    -DCMAKE_TOOLCHAIN_FILE=/workspace/cmake/toolchain-mingw.cmake \
    -DCMAKE_BUILD_TYPE=Release

make -j$(nproc)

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