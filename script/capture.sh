#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
lab=${1:-build-mac/GlimlowLab}
if (( $# )); then shift; fi
mkdir -p dist
"$lab" >dist/metal-benchmark.txt
index=0
while IFS= read -r name; do
  ((index+=1))
  if (( $# )) && [[ " $* " != *" $name "* ]]; then continue; fi
  art=$(printf '%s' "$name" | tr '[:upper:]' '[:lower:]')
  "$lab" 1280 720 1 "$index" 40 |
    ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -s 1280x720 -i - -frames:v 1 -f image2pipe -c:v png - |
    cwebp -quiet -q 88 -o "public/assets/$art.webp" -- -
  # Supersample fine lines and star fields for steadier 540p recordings.
  width=960 height=540
  case $art in ember|nebula|atlas|grove|chime) width=1920 height=1080;; esac
  "$lab" "$width" "$height" 450 "$index" 40 |
    ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -s "${width}x${height}" -r 30 -i - \
      -vf scale=960:540:flags=lanczos -pix_fmt yuv420p -c:v libx264 -preset fast -crf 21 -movflags +faststart "public/assets/$art.mp4"
done < <(sed -n 's/^PRESET(\([A-Za-z]*\))$/\1/p' src/presets.def)
"$lab" 1280 720 "$((index*78))" "$((index+1))" 40 |
  ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -s 1280x720 -r 30 -i - -pix_fmt yuv420p -c:v libx264 -preset fast -crf 18 -movflags +faststart dist/Glimlow-cycle.mp4
