#!/bin/bash
# Builds SteadyTouchBar and installs it into /Applications.
#   ./install.sh           install or update
#   ./install.sh detect    find the working brightness method again
set -u
cd "$(dirname "$0")" || exit 1

ID="io.github.steadytouchbar"
APP="/Applications/SteadyTouchBar.app"
[ -w /Applications ] || APP="$HOME/Applications/SteadyTouchBar.app"
EXE="$APP/Contents/MacOS/SteadyTouchBar"
DATA="$HOME/Library/Application Support/SteadyTouchBar"

die() { echo "Error: $*" >&2; exit 1; }
[ "$(uname -s)" = "Darwin" ] || die "macOS only"
[ "$(id -u)" -ne 0 ] || die "run without sudo"

quit_app() {  # the app restores the Touch Bar when it quits
  local i
  pkill -x "$1" || return 0
  for i in 1 2 3 4 5 6 7 8 9 10; do pgrep -x "$1" >/dev/null || return 0; sleep 0.5; done
  die "$1 does not quit, quit it from its menu and try again"
}

limit() { perl -e 'alarm shift; exec @ARGV or exit 127' "$@" </dev/null; }

ask() {
  local a
  while :; do
    printf '%s [y/n]: ' "$1"
    read -r a || return 1
    case "$a" in
      y*|Y*|т*|Т*) echo "$1 yes" >> "$OUT"; return 0 ;;
      n*|N*|н*|Н*) echo "$1 no" >> "$OUT"; return 1 ;;
    esac
  done
}

detect() {
  local n found=0
  mkdir -p "$DATA"
  OUT="$DATA/detect.txt"
  { sw_vers; sysctl -n hw.model; "$EXE" --dump; } > "$OUT" 2>&1
  echo
  echo "Looking for a brightness method that works on this Mac (up to 4 tries, 8 seconds each)."
  echo "Each time the Touch Bar should be dim for 4 seconds, then bright for 4 seconds."
  for n in 1 2 3 4; do
    echo; echo ">> Try $n of 4: touch the Touch Bar, press Enter and watch it."
    read -r _
    printf '\n== method %s\n' "$n" >> "$OUT"
    limit 25 "$EXE" --try "$n" >> "$OUT" 2>&1
    echo "exit code: $?" >> "$OUT"
    if ask "Was it dim first and then clearly BRIGHTER?"; then found=$n; break; fi
  done
  defaults write "$ID" method -int "$found"
  echo
  if [ "$found" -gt 0 ]; then echo "Method $found works, the slider will use it."
  else echo "No method worked. The menu will only offer Dim and Off."; fi
  echo "Log: $OUT"
}

start_app() { open "$APP" || die "could not start the app"; echo "SteadyTouchBar is running, look for its icon in the menu bar."; }

if [ "${1:-}" = "detect" ]; then
  [ -x "$EXE" ] || die "install the app first: ./install.sh"
  quit_app SteadyTouchBar; detect; start_app
  exit 0
fi

./build.sh || die "build failed"
quit_app SteadyTouchBar
mkdir -p "$(dirname "$APP")"
rm -rf "/Applications/SteadyTouchBar.app" "$HOME/Applications/SteadyTouchBar.app"   # never leave two copies
mv build/SteadyTouchBar.app "$APP" || die "cannot install into $APP"
start_app
