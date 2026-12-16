#!/bin/sh
# Проверка подмены steamwebhelper.exe обёрткой (на поддельных файлах)
set -u
BIN="${1:-build/WineDeck}"; H="$(mktemp -d)"; fail=0
S="$H/WineDeck/prefix/drive_c/Program Files (x86)/Steam"; D="$S/bin/cef/cef.win64"
mkdir -p "$D"; touch "$S/steam.exe"
head -c 50000 /dev/urandom > "$D/steamwebhelper.exe"; ORIG=$(cksum < "$D/steamwebhelper.exe")
printf 'MZfake WINEDECK_WEBHELPER_WRAPPER end' > "$H/wrapper.exe"
printf '#!/bin/sh\nexit 0\n' > "$H/fakewine"; chmod +x "$H/fakewine"; echo "$H/fakewine" > "$H/WineDeck/wine_path"
export HOME="$H" WINEDECK_WRAPPER="$H/wrapper.exe"
t() { [ "$1" = ok ] && echo "PASS $2" || { echo "FAIL $2"; fail=1; }; }
"$BIN" --call 'fix_webhelper||' >/dev/null
grep -q WINEDECK_WEBHELPER_WRAPPER "$D/steamwebhelper.exe" && t ok "обёртка на месте steamwebhelper.exe" || t no "обёртка на месте"
[ "$(cksum < "$D/steamwebhelper_real.exe")" = "$ORIG" ] && t ok "настоящий файл сохранён как _real" || t no "настоящий файл сохранён"
[ "$(wc -c < "$D/steamwebhelper.exe")" -eq 50000 ] && t ok "размер дополнен до исходного" || t no "размер дополнен"
"$BIN" --call 'fix_webhelper||' >/dev/null
[ "$(cksum < "$D/steamwebhelper_real.exe")" = "$ORIG" ] && t ok "повторный вызов ничего не ломает" || t no "повторный вызов"
# Steam обновился и вернул настоящий файл (другой)
head -c 60000 /dev/urandom > "$D/steamwebhelper.exe"; NEW=$(cksum < "$D/steamwebhelper.exe")
"$BIN" --call 'steam_run||' >/dev/null; sleep 1
[ "$(cksum < "$D/steamwebhelper_real.exe")" = "$NEW" ] && grep -q WINEDECK_WEBHELPER_WRAPPER "$D/steamwebhelper.exe" && t ok "после обновления Steam подмена повторена при запуске" || t no "после обновления Steam"
echo "webhelper=0" > "$H/WineDeck/settings.txt"; head -c 1000 /dev/urandom > "$D/steamwebhelper.exe"
"$BIN" --call 'fix_webhelper||' >/dev/null
grep -q WINEDECK_WEBHELPER_WRAPPER "$D/steamwebhelper.exe" && t no "webhelper=0 отключает подмену" || t ok "webhelper=0 отключает подмену"
# две папки cef (win64 и win7x64): подменяются обе
D2="$S/bin/cef/cef.win7x64"; mkdir -p "$D2"; rm -f "$H/WineDeck/settings.txt"
head -c 7000 /dev/urandom > "$D2/steamwebhelper.exe"; head -c 3000 /dev/urandom > "$D/steamwebhelper.exe"; rm -f "$D/steamwebhelper_real.exe"
"$BIN" --call 'fix_webhelper||' >/dev/null
grep -q WINEDECK_WEBHELPER_WRAPPER "$D/steamwebhelper.exe" && grep -q WINEDECK_WEBHELPER_WRAPPER "$D2/steamwebhelper.exe" && t ok "обе папки cef подменены" || t no "обе папки cef"
[ "$(wc -c < "$D2/steamwebhelper.exe")" -eq 7000 ] && t ok "размер второй папки сохранён" || t no "размер второй папки"
# флаги обёртки: по умолчанию и из settings.txt (webflags)
rm -f "$H/WineDeck/settings.txt"; "$BIN" --call 'fix_webhelper||' >/dev/null
[ "$(cat "$D/steamwebhelper_flags.txt")" = "--disable-gpu --single-process" ] && t ok "флаги по умолчанию записаны" || t no "флаги по умолчанию"
echo "webflags=--disable-gpu --js-flags=--jitless" > "$H/WineDeck/settings.txt"; "$BIN" --call 'fix_webhelper||' >/dev/null
[ "$(cat "$D/steamwebhelper_flags.txt")" = "--disable-gpu --js-flags=--jitless" ] && t ok "webflags из settings.txt записаны" || t no "webflags из settings.txt"
echo 'webflags=--bad;rm -rf' > "$H/WineDeck/settings.txt"; "$BIN" --call 'fix_webhelper||' >/dev/null
grep -q ';' "$D/steamwebhelper_flags.txt" && t no "опасные символы в webflags отклонены" || t ok "опасные символы в webflags отклонены"
exit $fail
