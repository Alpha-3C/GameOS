#!/bin/bash
set -eu
# Compile in a native Linux directory to avoid slow bind-mount metadata operations.
tmp=$(mktemp -d)
trap 'rm -rf "$tmp"' EXIT
tar -xzf cache/mgba.tar.gz -C "$tmp" --strip-components=1
# Generic enables extra tools that require the full frontend API.
sed -i 's/set(ENABLE_EXTRA ON)/set(ENABLE_EXTRA OFF)/g' "$tmp/CMakeLists.txt"
# Static try-compiles cannot detect missing linker symbols. Explicitly
# disable unavailable functions so mGBA uses its built-in fallbacks.
cmake -S "$tmp" -B "$tmp/out" -G Ninja \
    -DCMAKE_SYSTEM_NAME=Generic -DCMAKE_TRY_COMPILE_TARGET_TYPE=STATIC_LIBRARY \
    -DHAVE_CRC32=OFF -DHAVE_SNPRINTF_L=OFF -DHAVE_POPCOUNT32=OFF \
    -DCMAKE_C_COMPILER=arm-none-eabi-gcc -DCMAKE_CXX_COMPILER=arm-none-eabi-g++ \
    -DCMAKE_C_FLAGS="$1" -DCMAKE_BUILD_TYPE=Release \
    -DLIBMGBA_ONLY=ON -DM_CORE_GB=OFF -DM_CORE_GBA=ON
cmake --build "$tmp/out" --target mgba -j 6
mkdir -p build/include
cp -r "$tmp/include/." "$tmp/out/include/." build/include/
cp "$tmp/out/libmgba.a" build/
