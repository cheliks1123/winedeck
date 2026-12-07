#!/bin/sh
# Запуск собранного бинарника в режиме --selftest на фейковой домашней папке
set -eu
BIN="${1:-build/WineDeck}"
FAKE="$(mktemp -d)"
sh "$(dirname "$0")/make_fixture.sh" "$FAKE"
OUT="$(HOME="$FAKE" "$BIN" --selftest)"
echo "$OUT"
fail=0
for need in 'IMG "data:image/jpeg;base64' "UI_BYTES" "Counter-Strike 2" "ELDEN RING" "Portal 2" '"src":"wine"'; do
  echo "$OUT" | grep -q "$need" && echo "PASS $need" || { echo "FAIL $need"; fail=1; }
done
UIB="$(echo "$OUT" | sed -n 's/^UI_BYTES //p')"
[ "${UIB:-0}" -gt 1000 ] && echo "PASS ui.html загружен" || { echo "FAIL ui.html пуст"; fail=1; }
[ -n "${EXPECT_WINE:-}" ] && { echo "$OUT" | grep -q "$EXPECT_WINE" && echo "PASS wine найден" || { echo "FAIL wine не найден"; fail=1; }; }
exit $fail
