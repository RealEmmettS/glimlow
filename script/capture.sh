#!/bin/bash
set -euo pipefail
lab=${1:-build-mac/GlimlowLab}
mkdir -p dist
"$lab" >dist/metal-benchmark.txt
i=3
for art in bloom ember echo; do
  ((i+=1))
  "$lab" 1280 720 1 "$i" 40 | ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -s 1280x720 -i - -frames:v 1 -f image2pipe -c:v png - | cwebp -quiet -q 88 -o public/assets/$art.webp -- -
  "$lab" 960 540 450 "$i" 40 | ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -s 960x540 -r 30 -i - -pix_fmt yuv420p -c:v libx264 -preset fast -crf 21 -movflags +faststart public/assets/$art.mp4
done
"$lab" 1280 720 469 7 40 | ffmpeg -loglevel error -y -f rawvideo -pixel_format bgra -s 1280x720 -r 30 -i - -pix_fmt yuv420p -c:v libx264 -preset fast -crf 18 -movflags +faststart dist/Glimlow-cycle.mp4
