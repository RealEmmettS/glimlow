#!/bin/bash
# Use a private server with no sound hardware or real playback clients.
set -euo pipefail
temp=$(mktemp -d /tmp/glimlow-test.XXXXXXXX)
export HOME="$temp" XDG_RUNTIME_DIR="$temp" PULSE_SERVER="unix:$temp/socket"
cleanup() {
    if [[ -n "${player:-}" ]]; then kill "$player" 2>/dev/null || true; fi
    kill -CONT "$server" 2>/dev/null || true
    kill "$server" 2>/dev/null || true
    wait "$server" 2>/dev/null || true
    rm -rf "$temp"
}
pulseaudio -n --daemonize=no --exit-idle-time=-1 --use-pid-file=no \
  --load="module-native-protocol-unix socket=$temp/socket" \
  --load="module-null-sink sink_name=glimlow rate=48000" >"$temp/pulse.log" 2>&1 &
server=$!
trap cleanup EXIT
for _ in {1..60}; do
    if pactl info >/dev/null 2>&1; then break; fi
    sleep .1
done
pactl list short sources | grep -F 'glimlow.monitor' || { cat "$temp/pulse.log"; exit 1; }
python3 - "$temp/tone.raw" <<'PY'
import math,sys,array
tone=array.array('h',(round(9000*math.sin(2*math.pi*780*n/48000)) for n in range(48000)))
with open(sys.argv[1],'wb') as out:
    for _ in range(8): tone.tofile(out)
PY
paplay --raw --format=s16le --channels=1 --rate=48000 --device=glimlow "$temp/tone.raw" &
player=$!
timeout 15 build-linux/OutputCheck
# Keep the private socket open without answering a new connection.
kill -STOP "$server"
timeout 10 build-linux/OutputCheck --stalled
