#!/bin/bash
# Exercise the installed watcher in a disposable D-Bus and X11 session.
set -euo pipefail
config=$(mktemp -d)
export XDG_CONFIG_HOME="$config" GDK_BACKEND=x11
trap 'rm -rf "$config"' EXIT
mkdir -p "$config/autostart"
entry="$config/autostart/glimlow-idle.desktop"
cat > "$entry" <<'END'
[Desktop Entry]
Type=Application
Name=Glimlow automatic screen saver
Exec="/usr/bin/glimlow" --idle-watch 1
X-Glimlow-Idle=true
END
glimlow --idle-watch 1 &
watcher=$!
sleep 2
kill -0 "$watcher"
rm "$entry"
for _ in {1..30}; do
    if ! kill -0 "$watcher" 2>/dev/null; then
        wait "$watcher"
        echo 'Automatic saver monitor exited after removal'
        exit 0
    fi
    sleep .1
done
kill "$watcher"
exit 1
