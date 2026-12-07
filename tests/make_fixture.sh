#!/bin/sh
# Делает фейковую домашнюю папку: основной префикс + бутылка Whisky + доп. диск D: с играми
set -e
H="$1"
S="$H/WineDeck/prefix/drive_c/Program Files (x86)/Steam/steamapps"
B="$H/Library/Containers/com.isaacmarovitz.Whisky/Bottles/abc/drive_c/Program Files (x86)/Steam/steamapps"
mkdir -p "$S" "$B" "$H/WineDeck/prefix/dosdevices" "$H/ext/steamapps"
ln -sfn "$H/ext" "$H/WineDeck/prefix/dosdevices/d:"
printf '"AppState"{"appid" "730" "name" "Counter-Strike 2" "SizeOnDisk" "35000000000"}' > "$S/appmanifest_730.acf"
printf '"libraryfolders"{"0"{"path" "C:\\\\Program Files (x86)\\\\Steam"}"1"{"path" "D:\\\\"}}' > "$S/libraryfolders.vdf"
printf '"AppState"{"appid" "1245620" "name" "ELDEN RING" "SizeOnDisk" "52000000000"}' > "$H/ext/steamapps/appmanifest_1245620.acf"
printf '"AppState"{"appid" "620" "name" "Portal 2" "SizeOnDisk" "12000000000"}' > "$B/appmanifest_620.acf"
mkdir -p "$H/WineDeck/cache"
{ printf '\377\330\377'; head -c 600 /dev/zero; } > "$H/WineDeck/cache/730_icon.jpg"   # фейковая закэшированная иконка
