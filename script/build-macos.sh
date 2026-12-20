#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
export PATH="$PWD/.tools/venv/bin:$PATH"
cmake -S . -B build-mac -DCMAKE_BUILD_TYPE=Release -DCMAKE_OSX_DEPLOYMENT_TARGET=13.0 '-DCMAKE_OSX_ARCHITECTURES=arm64;x86_64'
cmake --build build-mac --parallel
mkdir -p dist build-mac/Glimlow.iconset
for size in 16 32 128 256 512; do
  for scale in 1 2; do
    suffix=""; if [[ $scale = 2 ]]; then suffix=@2x; fi
    sips -Z "$((size*scale))" docs/icon-mac.png --out "build-mac/Glimlow.iconset/icon_${size}x${size}$suffix.png" >/dev/null
  done
done
mkdir -p build-mac/Glimlow.app/Contents/Resources
iconutil -c icns build-mac/Glimlow.iconset -o build-mac/Glimlow.app/Contents/Resources/Glimlow.icns
for bundle in Glimlow.app Glimlow.saver; do
  architectures=$(lipo -archs "build-mac/$bundle/Contents/MacOS/Glimlow")
  for arch in arm64 x86_64; do grep -qw "$arch" <<< "$architectures"; done
  codesign --force --sign - "build-mac/$bundle"
  codesign --verify --strict "build-mac/$bundle"
done
ctest --test-dir build-mac --output-on-failure
