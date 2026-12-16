#!/bin/bash
set -euo pipefail
cd "$(dirname "$0")/.."
app="$PWD/build-mac/Glimlow.app"
pkill -f "^$app/Contents/MacOS/Glimlow([ ]|$)" 2>/dev/null || true
script/build-macos.sh
case "${1:-run}" in
  run) open -n "$app";;
  --verify) open -n "$app"; sleep 1; pgrep -x Glimlow;;
  --debug) lldb "$app/Contents/MacOS/Glimlow";;
  --smoke-test) open -n -W --stderr "$PWD/build-mac/smoke.log" "$app" --args --smoke-test; cat build-mac/smoke.log;;
  *) echo 'Expected --verify, --debug or --smoke-test' >&2; exit 2;;
esac
