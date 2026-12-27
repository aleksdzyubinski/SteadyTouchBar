#!/bin/bash
# Quits SteadyStrip (which restores the Touch Bar) and removes it with its settings.
set -u
APP="$HOME/Applications/SteadyStrip.app"
[ -x "$APP/Contents/MacOS/SteadyStrip" ] && "$APP/Contents/MacOS/SteadyStrip" --unregister
if pkill -x SteadyStrip; then
  for i in 1 2 3 4 5 6 7 8 9 10; do pgrep -x SteadyStrip >/dev/null || break; sleep 0.5; done
  pgrep -x SteadyStrip >/dev/null && { echo "Quit SteadyStrip from its menu and try again" >&2; exit 1; }
fi
rm -rf "$APP" "$HOME/Library/Application Support/SteadyStrip"
defaults delete io.github.steadystrip >/dev/null 2>&1
echo "SteadyStrip removed."
