#!/bin/sh
# Local build on macOS 13+. Uses Apple's SDK and normal ad hoc signing.
set -eu
cd "$(dirname "$0")/.."
mkdir -p bin release
local_flag=
if [ "${TRAIL_LOCAL:-0}" = 1 ]; then local_flag=-DTRAIL_LOCAL; fi
for cpu in x86_64 arm64
do
  name="$cpu"
  if [ "$cpu" = arm64 ]; then name=aarch64; fi
  xcrun --sdk macosx clang++ -arch "$cpu" -mmacosx-version-min=13.0 \
    -std=c++17 -fobjc-arc -fblocks -fno-exceptions -fno-rtti -O3 -ffast-math -DNDEBUG $local_flag \
    -Wno-unqualified-std-cast-call -Wno-c++11-narrowing -Wno-deprecated-declarations \
    mac/main.mm -framework AppKit -framework Foundation -framework CoreFoundation \
    -framework CoreGraphics -framework ServiceManagement -framework Security -lz -Wl,-headerpad,0x4000 \
    -o "bin/$name.mac"
done
python3 mac/bundle.py
codesign --force --sign - release/PokeTrail.app
codesign --verify --strict --verbose=2 release/PokeTrail.app
lipo -archs release/PokeTrail.app/Contents/MacOS/PokeTrail
echo "Local build only. Distribution requires a Developer ID and notarization."
