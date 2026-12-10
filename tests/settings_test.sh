#!/bin/sh
# Проверка сохранения настроек (тема, цвет под игру, печать, фильтр библиотеки)
set -u
BIN="${1:-build/WineDeck}"; H="$(mktemp -d)"; export HOME="$H"
call() { "$BIN" --call "$1"; }
fail=0; has() { echo "$1" | grep -q "$2" && echo "PASS $3" || { echo "FAIL $3  ($1)"; fail=1; }; }
G="$(call 'settings_get||')"
has "$G" '"theme":"wine"' "по умолчанию тема Вино"; has "$G" '"accent":"0"' "цвет под игру по умолчанию выключен"
has "$G" '"typing":"1"' "печать в терминале по умолчанию включена"; has "$G" '"sort":"name"' "сортировка по имени"; has "$G" '"src":"all"' "источник: все"
call 'settings_set|theme_black|' >/dev/null; call 'settings_set|src_mac|' >/dev/null
G="$(call 'settings_get||')"
has "$G" '"theme":"black"' "тема сохраняется между запусками"; has "$G" '"src":"mac"' "фильтр сохраняется, не затирая тему"
has "$(call 'settings_set|theme_pink|')" 'error' "неизвестная тема отклоняется"
has "$(call 'settings_set|nonsense|')" 'error' "неизвестная настройка отклоняется"
call 'settings_set|theme_ocean|' >/dev/null; has "$(call 'settings_get||')" '"theme":"ocean"' "новая тема Океан сохраняется"
has "$(call 'settings_set|color_ffd400|')" 'ok' "свой цвет акцента принимается"; has "$(call 'settings_get||')" '"color":"ffd400"' "свой цвет акцента сохраняется"
has "$(call 'settings_set|color_zzzzzz|')" 'error' "неверный цвет отклоняется"; has "$(call 'settings_set|color_ffd40|')" 'error' "короткий цвет отклоняется"
has "$(call 'settings_set|radius_l|')" 'ok' "форма Круглые принимается"; has "$(call 'settings_set|radius_xx|')" 'error' "неизвестная форма отклоняется"
has "$(call 'settings_set|glow_0|')" 'ok' "свечение выключается"; has "$(call 'settings_get||')" '"glow":"0"' "свечение сохраняется"
call 'settings_set|theme_black|' >/dev/null
echo 'theme=zzz' >> "$H/WineDeck/settings.txt"
has "$(call 'settings_get||')" '"theme":"black"' "битая запись в файле игнорируется"
[ -f "$H/WineDeck/settings.txt" ] && echo "PASS файл настроек создан" || { echo "FAIL файл настроек создан"; fail=1; }
exit $fail
