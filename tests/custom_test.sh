#!/bin/sh
# Свои программы: добавление (hex-аргументы), список, запуск на поддельном wine, удаление, дроп через поддельный mdfind
set -u
BIN="${1:-build/WineDeck}"; H="$(mktemp -d)"; fail=0
ok() { echo "PASS $1"; }; bad() { echo "FAIL $1"; fail=1; }
hex() { printf %s "$1" | od -An -tx1 | tr -d ' \n'; }
mkdir -p "$H/WineDeck/prefix/drive_c/Games/Cool Game/bin" "$H/Games/it's mine"
printf 'MZbig' > "$H/Games/it's mine/main.exe"; head -c 5000 /dev/zero >> "$H/Games/it's mine/main.exe"
printf 'MZ' > "$H/Games/it's mine/unins000.exe"
printf 'MZ' > "$H/WineDeck/prefix/drive_c/Games/Cool Game/bin/cool.exe"
printf 'x' > "$H/Games/notes.txt"
printf '#!/bin/sh\necho "ARGS $@" >> "%s/args.txt"\necho "CWD $(pwd)" >> "%s/args.txt"\n' "$H" "$H" > "$H/fakewine"; chmod +x "$H/fakewine"
echo "$H/fakewine" > "$H/WineDeck/wine_path"
export HOME="$H" WINEDECK_STEAM_RUNNING=0
call() { "$BIN" --call "$1"; }

R="$(call "custom_add|$(hex "$H/Games/it's mine")_|")"
echo "$R" | grep -q '"id":"c1"' && ok "папка: добавлена как c1" || bad "папка: $R"
L="$(call 'library||')"
echo "$L" | grep -q '"id":"c1","name":"it.s mine"' && echo "$L" | grep -q '"src":"custom"' && ok "в библиотеке есть c1 с src=custom" || bad "library: $L"
R="$(call "custom_add|$(hex "$H/Games/it's mine")_|")"
echo "$R" | grep -q '"id":"c1"' && [ "$(grep -c . "$H/WineDeck/custom.txt")" = 1 ] && ok "повторное добавление не плодит дубль" || bad "дубль: $R"
grep -q "main.exe" "$H/WineDeck/custom.txt" && ! grep -q unins "$H/WineDeck/custom.txt" && ok "в папке выбран main.exe, а не деинсталлятор" || bad "pickExe"
R="$(call "custom_add|$(hex 'C:\Games\Cool Game\bin\cool.exe')_$(hex 'Моя Игра')|")"
echo "$R" | grep -q '"id":"c2"' && call 'library||' | grep -q 'Моя Игра' && ok "путь C:\\... в префиксе WineDeck + имя в UTF-8" || bad "C: путь: $R"
R="$(call "custom_add|$(hex "$H/Games/notes.txt")_|")"; echo "$R" | grep -q error && ok ".txt отклонён" || bad ".txt: $R"
R="$(call "custom_add|$(hex "$H/nope.exe")_|")"; echo "$R" | grep -q error && ok "несуществующий путь отклонён" || bad "nope: $R"
R="$(call "custom_add|zz_|")"; echo "$R" | grep -q error && ok "не-hex отклонён" || bad "zz: $R"
R="$(call "custom_add|$(hex "~/Games/it's mine/main.exe")_$(hex ' Тест ')|")"; echo "$R" | grep -q '"id":"c1"' && ok "~ раскрывается" || bad "tilde: $R"

: > "$H/args.txt"; call 'play|c2|' >/dev/null; sleep 3
grep -q 'ARGS .*cool.exe' "$H/args.txt" && ok "play c2: wine получил cool.exe" || bad "play c2 args: $(cat "$H/args.txt")"
grep -q "CWD .*Cool Game/bin" "$H/args.txt" && ok "play c2: рабочая папка = папка exe" || bad "cwd"
: > "$H/args.txt"; call 'play|c1|' >/dev/null; sleep 3
grep -q "ARGS .*it's mine/main.exe" "$H/args.txt" && grep -q "CWD .*it's mine" "$H/args.txt" && ok "кавычка в пути не ломает запуск" || bad "quote: $(cat "$H/args.txt"; tail -5 "$H/WineDeck/log.txt")"
! grep -q -- '-cef' "$H/args.txt" && ! grep -q steam.exe "$H/args.txt" && ok "свой запуск не трогает Steam" || bad "steam в запуске"
call "custom_add|$(hex "$H/Games/notes.txt")_" >/dev/null; mkdir -p "$H/Games/x"; printf MZ > "$H/Games/x/a.exe"
R="$(call "custom_add|$(hex "$H/Games/x/a.exe")_$(hex "x'; touch $H/PWNED; echo '")|")"; ID="$(echo "$R" | sed 's/.*"id":"\(c[0-9]*\)".*/\1/')"
call "play|$ID|" >/dev/null; sleep 2
[ ! -e "$H/PWNED" ] && ok "имя с кавычками не исполняется как команда" || bad "ИНЪЕКЦИЯ через имя"
R="$(call 'play|c99|')"; echo "$R" | grep -q error && ok "play несуществующей записи -> ошибка" || bad "c99: $R"
rm "$H/WineDeck/prefix/drive_c/Games/Cool Game/bin/cool.exe"; R="$(call 'play|c2|')"; echo "$R" | grep -q 'не найден' && ok "удалённый файл -> понятная ошибка" || bad "missing: $R"

printf '#!/bin/sh\necho "%s/Games/it'"'"'s mine/main.exe"\necho "%s/.Trash/main.exe"\n' "$H" "$H" > "$H/fakemd"; chmod +x "$H/fakemd"
SZ="$(wc -c < "$H/Games/it's mine/main.exe" | tr -d ' ')"
R="$(WINEDECK_MDFIND="$H/fakemd" call "custom_drop|$(hex main.exe)_${SZ}_0|")"
echo "$R" | grep -q '"id":"c1"' && ok "drop: файл найден по имени и размеру" || bad "drop: $R"
R="$(WINEDECK_MDFIND="$H/fakemd" call "custom_drop|$(hex main.exe)_1_0|")"; echo "$R" | grep -q error && ok "drop: другой размер -> ошибка" || bad "drop size: $R"
R="$(call "custom_drop|$(hex ../x)_1_0|")"; echo "$R" | grep -q error && ok "drop: имя с / отклонено" || bad "drop slash: $R"

call 'custom_pick_result|' | grep -q pending && ok "pick: пока ничего не выбрано" || bad "pick pending"
printf '/Users/x/a.exe\n' > "$H/WineDeck/pick.txt"; call 'custom_pick_result|' | grep -q '"path":"/Users/x/a.exe"' && [ ! -f "$H/WineDeck/pick.txt" ] && ok "pick: результат отдан и файл удалён" || bad "pick result"
R="$(call 'custom_remove|c2|')"; echo "$R" | grep -q ok && ! call 'library||' | grep -q '"c2"' && ok "remove" || bad "remove: $R"
R="$(call 'custom_remove|c2|')"; echo "$R" | grep -q error && ok "remove повторно -> ошибка" || bad "remove twice"
call 'settings_set|src_custom|' | grep -q ok && call 'settings_set|font_inter|' | grep -q ok && ! call 'settings_set|font_Bad1|' | grep -q '"ok"' && ok "settings: src=custom, font" || bad "settings"
exit $fail
