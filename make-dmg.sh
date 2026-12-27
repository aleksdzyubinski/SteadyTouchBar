#!/bin/bash
# Builds dist/SteadyTouchBar-<version>.dmg: drag the app to Applications to install it.
# Signs with a Developer ID and notarizes if these are set, otherwise signs ad hoc:
#   SIGN_ID="Developer ID Application: Name (TEAMID)"  NOTARY_PROFILE=<notarytool keychain profile>
set -eu
cd "$(dirname "$0")"
VERSION=$(/usr/libexec/PlistBuddy -c "Print CFBundleShortVersionString" Resources/Info.plist)
DMG="dist/SteadyTouchBar-$VERSION.dmg"
./build.sh
if [ -n "${SIGN_ID:-}" ]; then
  codesign --force --options runtime --timestamp --sign "$SIGN_ID" build/SteadyTouchBar.app
fi
codesign --verify --strict build/SteadyTouchBar.app

STAGE=$(mktemp -d)
trap 'rm -rf "$STAGE"' EXIT
mv build/SteadyTouchBar.app "$STAGE/"               # moved, so no stray copy shows up in Spotlight
ln -s /Applications "$STAGE/Applications"
mkdir -p dist
rm -f "$DMG"
hdiutil create -quiet -volname "SteadyTouchBar $VERSION" -srcfolder "$STAGE" -fs HFS+ -format UDZO "$DMG"

if [ -n "${SIGN_ID:-}" ] && [ -n "${NOTARY_PROFILE:-}" ]; then
  codesign --timestamp --sign "$SIGN_ID" "$DMG"
  xcrun notarytool submit "$DMG" --keychain-profile "$NOTARY_PROFILE" --wait
  xcrun stapler staple "$DMG"
fi
hdiutil verify -quiet "$DMG"
echo "Built $DMG"
shasum -a 256 "$DMG"
