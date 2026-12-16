#!/bin/sh
# Собирает WineDeck.app (нужно после cmake-сборки в ./build) и zip с ним. Только macOS.
set -eu
APP=WineDeck.app
rm -rf "$APP" WineDeck.zip
mkdir -p "$APP/Contents/MacOS" "$APP/Contents/Resources"
cp build/WineDeck "$APP/Contents/MacOS/WineDeck"
cp ui.html "$APP/Contents/Resources/ui.html"
# обёртка steamwebhelper (чинит чёрное окно Steam): собираем, если есть mingw, иначе берём готовую рядом
if [ ! -f steamwebhelper_wrapper.exe ] && command -v x86_64-w64-mingw32-gcc >/dev/null 2>&1; then
  x86_64-w64-mingw32-gcc -O2 -s -mwindows -o steamwebhelper_wrapper.exe wrapper/steamwebhelper_wrapper.c
fi
if [ -f steamwebhelper_wrapper.exe ]; then cp steamwebhelper_wrapper.exe "$APP/Contents/Resources/"; else echo "ВНИМАНИЕ: нет steamwebhelper_wrapper.exe, окно Steam может быть чёрным"; fi
# иконка: на macOS пересобираем из iconset, иначе берём готовую
if command -v iconutil >/dev/null 2>&1; then
  iconutil -c icns assets/AppIcon.iconset -o "$APP/Contents/Resources/AppIcon.icns" || cp assets/AppIcon.icns "$APP/Contents/Resources/AppIcon.icns"
else
  cp assets/AppIcon.icns "$APP/Contents/Resources/AppIcon.icns"
fi
cat > "$APP/Contents/Info.plist" <<'PLIST'
<?xml version="1.0" encoding="UTF-8"?>
<!DOCTYPE plist PUBLIC "-//Apple//DTD PLIST 1.0//EN" "http://www.apple.com/DTDs/PropertyList-1.0.dtd">
<plist version="1.0"><dict>
<key>CFBundleName</key><string>WineDeck</string>
<key>CFBundleDisplayName</key><string>WineDeck</string>
<key>CFBundleIdentifier</key><string>dev.winedeck.app</string>
<key>CFBundleExecutable</key><string>WineDeck</string>
<key>CFBundleIconFile</key><string>AppIcon</string>
<key>CFBundlePackageType</key><string>APPL</string>
<key>CFBundleVersion</key><string>1</string>
<key>CFBundleShortVersionString</key><string>0.1.0</string>
<key>LSMinimumSystemVersion</key><string>11.0</string>
<key>NSHighResolutionCapable</key><true/>
<key>NSAppTransportSecurity</key><dict><key>NSAllowsArbitraryLoads</key><true/></dict>
</dict></plist>
PLIST
[ -s "$APP/Contents/Resources/AppIcon.icns" ] || { echo "нет иконки в .app"; exit 1; }
codesign --force --deep -s - "$APP"   # ad-hoc подпись, чтобы M-чипы вообще запускали бинарник
ditto -c -k --keepParent "$APP" WineDeck.zip
echo "Готово: WineDeck.zip"
