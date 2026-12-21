#!/bin/sh
# Проверка: Steam запускается с флагами против чёрного окна (на поддельном wine, который пишет свои аргументы в файл)
set -u
BIN="${1:-build/WineDeck}"; H="$(mktemp -d)"
mkdir -p "$H/WineDeck/prefix/drive_c/Program Files (x86)/Steam"
touch "$H/WineDeck/prefix/drive_c/Program Files (x86)/Steam/steam.exe"
printf '#!/bin/sh\necho "$@" >> "%s/args.txt"\necho "$WINEPREFIX" >> "%s/pfx.txt"\n' "$H" "$H" > "$H/fakewine"; chmod +x "$H/fakewine"
echo "$H/fakewine" > "$H/WineDeck/wine_path"
export HOME="$H"; fail=0
chk() { grep -q -- "$1" "$H/args.txt" 2>/dev/null && echo "PASS $2" || { echo "FAIL $2"; fail=1; }; }
"$BIN" --call 'steam_run||' >/dev/null; sleep 1
chk '-cef-disable-gpu-compositing' "Steam: по умолчанию -cef-disable-gpu-compositing"
chk '-cef-disable-gpu ' "Steam: по умолчанию -cef-disable-gpu"
export WINEDECK_STEAM_RUNNING=0
"$BIN" --call 'play|730|' >/dev/null; sleep 1
chk '-applaunch 730' "игра: -applaunch 730"
[ "$(grep -c -- '-cef-disable-gpu-compositing' "$H/args.txt")" -ge 2 ] && echo "PASS игра при выключенном Steam: флаги Steam переданы" || { echo "FAIL игра: флаги Steam"; fail=1; }
: > "$H/args.txt"; WINEDECK_STEAM_RUNNING=1 "$BIN" --call 'play|730|' >/dev/null; sleep 1
chk '-applaunch 730' "игра при запущенном Steam: -applaunch 730"
! grep -q -- '-cef-disable-gpu' "$H/args.txt" && echo "PASS игра при запущенном Steam: без -cef-disable-gpu" || { echo "FAIL игре отдали флаги CEF"; fail=1; }
echo "gpu=1" > "$H/WineDeck/settings.txt"; : > "$H/args.txt"; "$BIN" --call 'steam_run||' >/dev/null; sleep 1
! grep -q -- '-cef-disable-gpu' "$H/args.txt" && echo "PASS gpu=1: без -cef-disable-gpu" || { echo "FAIL gpu=1"; fail=1; }
grep -qx "$H/WineDeck/prefix" "$H/pfx.txt" && echo "PASS wine получает WINEPREFIX (запуск в нужном префиксе)" || { echo "FAIL wine не получил WINEPREFIX"; fail=1; }
grep -q 'reg add HKCU\\Software\\Wine\\WineDbg /v ShowCrashDialog /t REG_DWORD /d 0' "$H/args.txt" && echo "PASS окно ошибки Wine отключено (ShowCrashDialog=0)" || { echo "FAIL ShowCrashDialog"; fail=1; }
exit $fail
