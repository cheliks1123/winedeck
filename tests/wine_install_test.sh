#!/bin/sh
# Проверка установки Wine из WineDeck на поддельном «GitHub»: локальный сервер с архивом-пустышкой.
# Запуск: sh tests/wine_install_test.sh build/WineDeck
set -u
BIN="${1:-build/WineDeck}"
T="$(mktemp -d)"; H="$T/home"; mkdir -p "$H" "$T/srv" "$T/pkg/Wine Staging.app/Contents/Resources/wine/bin"
printf '#!/bin/sh\necho wine-11.99-fake\n' > "$T/pkg/Wine Staging.app/Contents/Resources/wine/bin/wine"
chmod +x "$T/pkg/Wine Staging.app/Contents/Resources/wine/bin/wine"
head -c 300000 /dev/urandom > "$T/pkg/Wine Staging.app/blob.bin"   # чтобы архив был достаточно большим для обрыва и отмены
tar -cJf "$T/srv/wine-staging-11.99-macos-x64.tar.xz" -C "$T/pkg" "Wine Staging.app"
cp "$T/srv/wine-staging-11.99-macos-x64.tar.xz" "$T/srv/wine-devel-11.98-macos-x64.tar.xz"
cp "$T/srv/wine-staging-11.99-macos-x64.tar.xz" "$T/srv/wine-stable-11.97-macos-x64.tar.xz"
D="$(cd "$(dirname "$0")" && pwd)"
PORT="$(python3 -c "import socket;s=socket.socket();s.bind(('127.0.0.1',0));print(s.getsockname()[1])")"
python3 "$D/flaky_server.py" "$T/srv" "$PORT" >/dev/null 2>&1 & SRV=$!
trap 'kill $SRV 2>/dev/null' EXIT
python3 - "$T" "$PORT" <<'PY'
import hashlib, json, os, sys
t, port = sys.argv[1], sys.argv[2]
def asset(name, digest):
    p = f"{t}/srv/{name}"
    return {"name": name, "uploader": {"login": "x", "id": 1}, "content_type": "application/x-xz", "state": "uploaded",
            "size": os.path.getsize(p), "digest": digest, "download_count": 0,
            "browser_download_url": f"http://127.0.0.1:{port}/{name}"}
good = "sha256:" + hashlib.sha256(open(f"{t}/srv/wine-staging-11.99-macos-x64.tar.xz", "rb").read()).hexdigest()
json.dump([{"tag_name": "11.99", "assets": [asset("wine-staging-11.99-macos-x64.tar.xz", good),
                                           asset("wine-devel-11.98-macos-x64.tar.xz", "sha256:" + "0" * 64),
                                           asset("wine-stable-11.97-macos-x64.tar.xz", good)]}], open(f"{t}/rel.json", "w"))
PY
export WINEDECK_RETRY_SLEEP=1 HOME="$H" WINEDECK_WINE_API="file://$T/rel.json" WINEDECK_WINE_URL_PREFIX="http://127.0.0.1:$PORT/"
call() { "$BIN" --call "$1"; }
fail=0; ok() { echo "PASS $1"; }; bad() { echo "FAIL $1"; fail=1; }
has() { echo "$1" | grep -q "$2" && ok "$3" || { bad "$3"; echo "  получено: $1"; }; }
poll() { i=0; while [ $i -lt 80 ]; do out="$(call 'wine_status||')"; case "$out" in *'"state":"done"'*|*'"state":"error"'*) echo "$out"; return;; esac; i=$((i+1)); sleep 0.5; done; echo "$out"; }

call 'wine_list||' >/dev/null; sleep 1
L="$(call 'wine_list||')"
has "$L" '"kind":"staging"' "список версий: staging"
has "$L" '"kind":"devel"' "список версий: devel"
has "$(call 'wine_installed||')" '"items":\[\]' "сначала ничего не установлено"

call 'wine_install|0|' >/dev/null
S="$(poll)"
has "$S" '"state":"done"' "установка staging завершилась"
I="$(call 'wine_installed||')"
[ -s "$H/WineDeck/wine_retries" ] && ok "обрыв связи пережит: докачка сработала" || bad "обрыв связи пережит: докачка сработала"
has "$I" '"id":"11_99_staging"' "версия появилась в списке установленных"
has "$I" '"label":"Staging 11.99"' "название версии читаемое"
has "$I" '"selected":"11_99_staging"' "новая версия выбрана автоматически"
has "$(call 'status||')" '/WineDeck/wine/11_99_staging/Wine Staging.app' "WineDeck использует установленный Wine"
W="$H/WineDeck/wine/11_99_staging/Wine Staging.app/Contents/Resources/wine/bin/wine"
[ "$("$W" --version)" = "wine-11.99-fake" ] && ok "Wine из архива запускается" || bad "Wine из архива запускается"
[ ! -e "$H/WineDeck/wine/.dl/wine-staging-11.99-macos-x64.tar.xz" ] && ok "скачанный архив удалён" || bad "скачанный архив удалён"

call 'wine_install|1|' >/dev/null
S="$(poll)"
has "$S" '"state":"error"' "неверная контрольная сумма: ошибка"
has "$S" 'Контрольная сумма не совпала' "понятное сообщение об ошибке"
has "$(call 'wine_installed||')" '"items":\[{"id":"11_99_staging"' "битая версия не установилась"
[ ! -e "$H/WineDeck/wine/11_98_devel" ] && ok "папка битой версии не осталась" || bad "папка битой версии не осталась"

call 'wine_install|2|' >/dev/null; sleep 2
has "$(call 'wine_status||')" '"state":"downloading"' "медленная установка идёт"
call 'wine_cancel||' >/dev/null; sleep 1
has "$(call 'wine_status||')" '"state":"idle"' "отмена: состояние idle"
[ ! -e "$H/WineDeck/wine/.dl/wine-stable-11.97-macos-x64.tar.xz.part" ] && ok "отмена: недокачанный файл удалён" || bad "отмена: недокачанный файл удалён"
PID="$(cat "$H/WineDeck/wine_pid")"
PS="$(ps -o stat= -p "$PID" 2>/dev/null | tr -d ' ')"   # пусто или Z (зомби) = процесс уже завершён
case "$PS" in ""|Z*) ok "отмена: процесс установки остановлен";; *) bad "отмена: процесс установки остановлен";; esac
pgrep -P "$PID" >/dev/null 2>&1 && bad "отмена: дочерние процессы остановлены" || ok "отмена: дочерние процессы остановлены"
has "$(call 'wine_use|nope|')" 'error' "выбор несуществующей версии отклоняется"
has "$(call 'wine_use|11_99_staging|')" 'ok' "выбор версии"
has "$(call 'wine_remove|11_99_staging|')" 'ok' "удаление версии"
has "$(call 'wine_installed||')" '"items":\[\]' "после удаления список пуст"
has "$(call 'wine_install|9|')" 'error' "неверный номер версии отклоняется"
echo; [ $fail -eq 0 ] && echo "ВСЁ ПРОШЛО" || echo "ЕСТЬ ПРОВАЛЫ"; exit $fail
