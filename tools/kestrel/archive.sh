#!/bin/zsh
# Package the Shipping target for direct Apple Silicon downloads.
set -euo pipefail
cd "${0:A:h:h:h}"
version=$(sed -n 's/^ProjectVersion=//p' unreal/Config/DefaultGame.ini)
[[ "$version" == <->.<->.<-> ]]
source_app="$PWD/build/skybound-shipping/Mac/PulsebreakUE-Mac-Shipping.app"
out="$PWD/build/release-$version"
mkdir -p "$out"
stage=$(mktemp -d "$out/stage.XXXXXX")
app="$stage/Pulsebreak Skybound.app"
ditto "$source_app" "$app"
info="$app/Contents/Info.plist"
plutil -replace CFBundleIdentifier -string com.xindomusic.pulsebreak.skybound "$info"
plutil -replace CFBundleName -string 'Pulsebreak Skybound' "$info"
plutil -replace CFBundleShortVersionString -string "$version" "$info"
plutil -replace CFBundleVersion -string "$version" "$info"
cp LICENSES.md assets/fonts/OFL-Barlow.txt assets/fonts/OFL-IBMPlexMono.txt "$app/Contents/Resources/"
plutil -create xml1 "$stage/sandbox.plist"
/usr/libexec/PlistBuddy -c "Add :com.apple.security.app-sandbox bool true" "$stage/sandbox.plist"
codesign --force --sign - --entitlements "$stage/sandbox.plist" "$app"
codesign --verify --deep --strict "$app"
zip="Pulsebreak-$version-macOS-arm64.zip"
ditto -c -k --norsrc --keepParent "$app" "$stage/$zip"
mv "$stage/$zip" "$out/$zip"
cd "$out"
shasum -a 256 "$zip" > "Pulsebreak-$version-SHA256SUMS.txt"
shasum -a 256 -c "Pulsebreak-$version-SHA256SUMS.txt"
