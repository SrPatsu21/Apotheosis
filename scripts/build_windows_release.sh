set -e

BUILD_ROOT="${BUILD_ROOT:-/workspace}"

mkdir -p "$BUILD_ROOT/windows-release"
cd "$BUILD_ROOT/windows-release"

cmake /workspace \
    -DCMAKE_TOOLCHAIN_FILE=/workspace/cmake/toolchain-mingw.cmake \
    -DCMAKE_BUILD_TYPE=Release

make -j$(nproc)

# Copy generated DLLs next to the executable
find "$BUILD_ROOT/windows" -mindepth 2 -type f -iname "*.dll" \
    -not -path "$BUILD_ROOT/windows/mods/*" \
    -exec cp -u {} "$BUILD_ROOT/windows/" \;

# Copy MinGW 64-bit runtime dependency
WINPTHREAD_DLL="/usr/x86_64-w64-mingw32/lib/libwinpthread-1.dll"

if [ -f "$WINPTHREAD_DLL" ]; then
    cp -u "$WINPTHREAD_DLL" "$BUILD_ROOT/windows-release/"
else
    echo "ERROR: 64-bit libwinpthread-1.dll not found"
    exit 1
fi