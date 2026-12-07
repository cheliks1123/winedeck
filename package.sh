#!/bin/sh
# Собирает WineDeck.app (нужно после cmake-сборки в ./build) и zip с ним. Только macOS.
set -eu
APP=WineDeck.app
rm -rf "$APP" WineDeck.zip
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp build/WineDeck "$APP/Contents/MacOS/WineDeck"
cp ui.html "$APP/Contents/Resources/ui.html"
cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>WineDeck</string>
<key>CFBundleDisplayName</key><string>WineDeck</string>
<key>CFBundleIdentifier</key><string>dev.winedeck.app</string>
<key>CFBundleExecutable</key><string>WineDeck</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>0.1.0</string>
<key>LSMinimumSystemVersion</key><string>11.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSAppTransportSecurity</key><dict><key>NSAllowsArbitraryLoads</key><true/></dict>
</dict></plist>
PLIST
codesign --force --deep -s - "$APP"   # ad-hoc подпись, чтобы M-чипы вообще запускали бинарник
ditto -c -k --keepParent "$APP" WineDeck.zip
echo "Готово: WineDeck.zip"
