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
  --smoke-test)
    : >build-mac/smoke.log
    open -n -W --stderr "$PWD/build-mac/smoke.log" "$app" --args --smoke-test
    cat build-mac/smoke.log
    grep -Eq 'verified [1-9][0-9]* screens, [1-9][0-9]* frames' build-mac/smoke.log || {
      echo 'No visible frames. Run the smoke test with the Mac unlocked and Glimlow active.' >&2; exit 1;
    };;

  *) echo 'Expected --verify, --debug or --smoke-test' >&2; exit 2;;
esac
