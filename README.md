# WineDeck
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
`brew install cmake` и `./build.sh`, затем `./build/WineDeck`. Или `sh package.sh` для WineDeck.app.

## Тесты и CI (.github/workflows/ci.yml)
- `python tests/ui_test.py` — интерфейс в Chromium (нужен `pip install playwright && playwright install chromium`)
- `sh tests/selftest.sh build/WineDeck` — поиск игр на фейковой папке, без окна
- GitHub Actions: ui-tests (Linux), build-macos (сборка + самотест + WineDeck.app в artifacts), wine-smoke (установка Wine и wineboot, может падать)
- `sh tests/wine_install_test.sh build/WineDeck` — установка Wine на поддельном сервере (sha256, ошибки, выбор, удаление)
- `python tests/icon_test.py` — иконка приложения (iconset, .icns, подключение в package.sh)
- CI job app-screenshots — скриншоты настоящего окна на macOS (artifact `screenshots`)
- Иконка: `assets/icon.svg` (исходник), `assets/AppIcon.iconset`, `assets/AppIcon.icns`
