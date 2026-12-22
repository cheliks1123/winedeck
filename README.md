# Swing
МакОС-приложение для запуска Steam и Windows-программ через Wine. Данные лежат в `~/WineDeck` (имя папки осталось прежним, чтобы не потерять префикс и Steam).
Mac-интерфейс для Wine + Steam (C++ / WebView). Сам находит установленные игры (основной префикс, ~/.wine, Whisky, CrossOver, доп. диски, нативный Steam).

## Wine
В приложении: иконка бокала (в «Инструментах» или значок статуса) открывает раздел Wine. Там список версий Gcenx (staging/devel/stable), установка с прогрессом и проверкой sha256, выбор и удаление версий. Rosetta на Apple Silicon ставится кнопкой.

Вручную (если нужно):
Homebrew-пакеты wine (`wine-stable` и др.) отключены с 2026-09-01. Ставь сборку Gcenx:
скачай `wine-stable-*-osx64.tar.xz` с https://github.com/Gcenx/macOS_Wine_builds/releases, распакуй,
перенеси `Wine Stable.app` в /Applications, затем `xattr -dr com.apple.quarantine "/Applications/Wine Stable.app"`.
На Apple Silicon нужен Rosetta: `softwareupdate --install-rosetta --agree-to-license`.
Свой путь к Wine: впиши в `~/WineDeck/wine_path`. Для DirectX и т.п. нужен `brew install winetricks`.

## Сборка
`brew install cmake` и `./build.sh`, затем `./build/Swing`. Или `sh package.sh` для Swing.app.

## Тесты и CI (.github/workflows/ci.yml)
- `python tests/ui_test.py` — интерфейс в Chromium (нужен `pip install playwright && playwright install chromium`)
- `sh tests/custom_test.sh build/Swing` — свои программы на поддельном wine
- `sh tests/selftest.sh build/Swing` — поиск игр на фейковой папке, без окна
- GitHub Actions: ui-tests (Linux), build-macos (сборка + самотест + Swing.app в artifacts), wine-smoke (установка Wine и wineboot, может падать)
- `sh tests/wine_install_test.sh build/Swing` — установка Wine на поддельном сервере (sha256, ошибки, выбор, удаление)
- `python tests/icon_test.py` — иконка приложения (iconset, .icns, подключение в package.sh)
- CI job app-screenshots — скриншоты настоящего окна на macOS (artifact `screenshots`)
- Иконка: `assets/icon.svg` (исходник), `assets/AppIcon.iconset`, `assets/AppIcon.icns`

## Свои программы и игры
Кнопка «+» в правом нижнем углу, либо перетащи `.exe`/`.bat`/`.msi`/`.lnk` или папку с игрой прямо в окно. Можно выбрать файл или папку системным окном либо вставить путь (`/Users/имя/Games/game.exe` или `C:\Games\game.exe`). Список хранится в `~/WineDeck/custom.txt`, в библиотеке такие записи помечены фильтром «Свои». Файлы при удалении записи не трогаются.
Шрифт интерфейса выбирается в Инструменты → Вид → Шрифт (веб-шрифты подгружаются из Google Fonts, без сети будет запасной системный).

## Чёрное окно Steam (Wine 11 на macOS)
Окно Steam рисует встроенный Chromium (`steamwebhelper.exe`), а mac-драйвер Wine 11 не умеет выводить Metal из дочернего процесса в окно. Лечение: WineDeck при запуске Steam подменяет `steamwebhelper.exe` обёрткой (`wrapper/steamwebhelper_wrapper.c`), которая запускает настоящий файл (`steamwebhelper_real.exe`) с `--disable-gpu --single-process`. Размер файла дополняется нулями. Обёртку собирает CI (mingw) и кладёт в `Swing.app/Contents/Resources`.
- При первом запуске Steam сам скачивает `steamwebhelper.exe`: закрой Steam и запусти ещё раз.
- После обновления Steam подмена повторяется при следующем запуске.
- Отключить: `webhelper=0` в `~/WineDeck/settings.txt`. Лог: `~/WineDeck/log.txt`.
- Сборка вручную: `x86_64-w64-mingw32-gcc -O2 -s -mwindows -o steamwebhelper_wrapper.exe wrapper/steamwebhelper_wrapper.c` (положить рядом с `package.sh`).
