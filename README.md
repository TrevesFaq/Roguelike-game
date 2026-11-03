# Roguelike-движок с модами

Стартовый проект по SRS «Roguelike-движок с поддержкой модов».
Стек: C++17, CMake >= 3.20, SFML 2.5/2.6, nlohmann/json >= 3.11.
SFML 3 использует другой API и сейчас не поддерживается.

Пока реализованы только проверка зависимостей и тестовое окно с зелёным квадратом.
Загрузка модов, бой, инвентарь, генерация и сохранения ещё не реализованы.

## Начало работы

Для Windows см. [установку VS Code](docs/windows-vscode.md).

Linux (Ubuntu/Debian с правами администратора):

```sh
sudo apt-get update
sudo apt-get install g++ cmake ninja-build libsfml-dev nlohmann-json3-dev gdb
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug
cmake --build build --parallel 2
ctest --test-dir build --output-on-failure
./build/roguelike
```

Для запуска окна требуется графическая сессия. `--self-test` работает без неё;
`--smoke-window` рисует три кадра и завершает процесс для проверки окружения.
Эти проверки не являются тестами ещё не реализованных игровых механик.

## Ветки

- `main` — стабильная основа.
- `develop` — объединение готовых изменений.
- `feature/core` — карта, сущности, ходы, бой, ИИ, инвентарь (FR-9–17).
- `feature/mods` — CSV/JSON, валидация, зависимости, реестр (FR-1–8).
- `feature/rendering` — IRenderer, SFML, HUD, текстуры (FR-18, FR-22).
- `feature/save-load` — сохранения и настройки (FR-19–21).
- `feature/tests` — тесты подсистем, покрытие, CI (NFR-7).

Все ветки изначально указывают на общий стартовый коммит. Разработку вести
в соответствующей ветке, объединять через PR в `develop`, релизы — в `main`.
Ядро не должно зависеть от SFML; текущий main.cpp — только проверка инструментов.
