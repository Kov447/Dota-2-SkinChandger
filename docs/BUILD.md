# Сборка и установка

## Готовая сборка для Windows

Файл `.exe` собирается в GitHub Actions (`.github/workflows/windows.yml`) на `windows-2022`, MSVC и Qt 6.7.3:

1. Конфигурация CMake, сборка Release, запуск тестов (`ctest`).
2. `windeployqt` добавляет DLL Qt, плагины платформы, стилей и драйвер SQLite.
3. Архив `D2CosmeticManager-win64.zip` и его SHA-256 выкладываются как артефакт сборки.

Сборка запускается при пуше в `main`, на тегах `v*`, на pull request и вручную (Actions → Windows build → Run workflow).

**Установка:** распакуйте архив в любую папку (например, `C:\Programs\D2CosmeticManager`) и запустите `D2CosmeticManager.exe`. Права администратора не нужны. Для удаления достаточно удалить папку и, при желании, `%APPDATA%\D2CosmeticManager`.

Для бенчмарка отдельно скачайте [PresentMon](https://github.com/GameTechDev/PresentMon/releases) и укажите путь к нему в настройках. PresentMon нужны права администратора или членство в группе «Пользователи журналов производительности».

## Сборка вручную на Windows

Нужно: Visual Studio 2022 (C++), CMake 3.21+, Ninja, Qt 6.4+ для MSVC 64-bit (модули по умолчанию, отдельные add-on не требуются).

```bat
:: из "x64 Native Tools Command Prompt for VS 2022"
set PATH=C:\Qt\6.7.3\msvc2019_64\bin;%PATH%
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
ctest --test-dir build --output-on-failure
mkdir dist && copy build\src\D2CosmeticManager.exe dist\
windeployqt --release dist\D2CosmeticManager.exe
```

## Сборка на Linux (для разработки и тестов)

```sh
sudo apt install cmake ninja-build g++ qt6-base-dev libqt6sql6-sqlite
cmake -S . -B build -G Ninja
cmake --build build
QT_QPA_PLATFORM=offscreen ./build/tests/d2cm_tests
./build/src/D2CosmeticManager
```

На Linux работает всё, кроме того, что зависит от Windows: счётчики ГП (PDH), определение ГП через DXGI и PresentMon. Вместо них используются `/proc` и `/sys`.

## Тесты

`tests/` содержит 7 наборов на Qt Test (38 тестов): ядро и i18n, VPK (чтение, запись, извлечение, защита от выхода за пределы папки, CRC и MD5), библиотека модов, проверка совместимости, профили и резервные копии, оптимизатор и бенчмарк, обновления (HTTPS, SHA-256, версии).

## Перевод

Строки интерфейса пишутся по-английски через `T("…")`, перевод лежит в `resources/i18n/ru.json`.

```sh
python3 tools/extract_strings.py src resources/i18n/ru.json            # отчёт: сколько строк не переведено или устарело
python3 tools/extract_strings.py src resources/i18n/ru.json --missing  # список непереведённых
```

Тест `CoreTests::i18nDictionaries` проверяет, что словарь загружается и что подстановки `%1…%9` совпадают.

## Демо-данные и снимки экрана

```sh
python3 tools/make_demo_fixture.py /tmp/demo
G="/tmp/demo/steam/steamapps/common/dota 2 beta"
for m in /tmp/demo/mods/*; do ./build/src/D2CosmeticManager --data-dir /tmp/demo/data --import "$m"; done
./build/src/D2CosmeticManager --data-dir /tmp/demo/data --game-dir "$G" --lang ru --page 1 --screenshot shot.png
```
