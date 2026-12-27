#!/bin/bash
# Builds build/SteadyStrip.app. Needs only Xcode Command Line Tools.
set -eu
cd "$(dirname "$0")"
xcode-select -p >/dev/null 2>&1 || { echo "Install the tools first: xcode-select --install" >&2; exit 1; }
APP="build/SteadyStrip.app"
rm -rf "$APP"
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp Resources/Info.plist "$APP/Contents/"
cp Resources/AppIcon.icns "$APP/Contents/Resources/"
clang -fobjc-arc -O2 -Wall -mmacosx-version-min=13.0 \
  -framework Cocoa -framework IOKit -framework ServiceManagement \
  -o "$APP/Contents/MacOS/SteadyStrip" Sources/main.m
codesign --force --sign - "$APP"
echo "Built $APP"
