#!/bin/bash
# Quits SteadyTouchBar (which restores the Touch Bar) and removes it with its settings.
set -u
for APP in /Applications/SteadyTouchBar.app "$HOME/Applications/SteadyTouchBar.app"; do
  [ -x "$APP/Contents/MacOS/SteadyTouchBar" ] && "$APP/Contents/MacOS/SteadyTouchBar" --unregister
done
if pkill -x SteadyTouchBar; then
  for i in 1 2 3 4 5 6 7 8 9 10; do pgrep -x SteadyTouchBar >/dev/null || break; sleep 0.5; done
  pgrep -x SteadyTouchBar >/dev/null && { echo "Quit SteadyTouchBar from its menu and try again" >&2; exit 1; }
fi
rm -rf /Applications/SteadyTouchBar.app "$HOME/Applications/SteadyTouchBar.app" "$HOME/Library/Application Support/SteadyTouchBar"
defaults delete io.github.steadytouchbar >/dev/null 2>&1
echo "SteadyTouchBar removed."
