# Windows 10/11: установка и запуск в VS Code

Готовый EXE и комплект с библиотеками для сборки лежат в [релизе](https://github.com/TrevesFaq/Roguelike-game/releases/tag/v0.1.0).
В комплекте есть `START-HERE.txt` и `Build-Game.cmd`. Шаги ниже описывают сборку после обычного клонирования репозитория.

## 1. Инструменты

Установите Git for Windows, VS Code и **Visual Studio Build Tools 2022**
с официальных сайтов git-scm.com, code.visualstudio.com и visualstudio.microsoft.com.
В Visual Studio Installer выберите **Desktop development with C++**:
MSVC v143 x64/x86, Windows SDK и C++ CMake tools for Windows.
VS Code — редактор; компилятор устанавливается отдельно через Build Tools.

В VS Code установите расширения:

- Microsoft C/C++ (`ms-vscode.cpptools`).
- Microsoft CMake Tools (`ms-vscode.cmake-tools`).

Они также появятся в рекомендациях проекта. Через терминал с доступной командой code:

```powershell
code --install-extension ms-vscode.cpptools
code --install-extension ms-vscode.cmake-tools
```

## 2. Библиотеки через vcpkg

Откройте **Developer PowerShell for VS 2022** (x64). В примерах рабочий каталог C:\dev;
если используете другой, замените его во всех командах.

```powershell
New-Item -ItemType Directory -Force C:\dev
Set-Location C:\dev
git clone https://github.com/microsoft/vcpkg.git
Set-Location vcpkg
# Фиксированный выпуск с SFML 2.6; текущий vcpkg может предоставлять SFML 3.
git checkout 2024.11.16
.\bootstrap-vcpkg.bat -disableMetrics
.\vcpkg.exe install sfml:x64-windows nlohmann-json:x64-windows
```

Используйте MSVC x64 для библиотек x64-windows. Не смешивайте их с MinGW.

## 3. Получение и сборка проекта

```powershell
Set-Location C:\dev
git clone https://github.com/TrevesFaq/Roguelike-game.git
Set-Location Roguelike-game
cmake -S . -B build -G "Visual Studio 17 2022" -A x64 "-DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake"
cmake --build build --config Debug --parallel 2
ctest --test-dir build -C Debug --output-on-failure
.\build\Debug\roguelike.exe
code .
```

Откроется главное меню игры «Литейный завод». Управление описано в [README](../README.md).
Проверка без окна: `.\build\Debug\roguelike.exe --self-test`.
В VS Code выберите kit Visual Studio 2022 x64, затем команды **CMake: Configure**,
**CMake: Build**, **CMake: Run Without Debugging** или **CMake: Debug**.
Если запускаете настройку впервые через VS Code, добавьте в локальный
игнорируемый `CMakeUserPresets.json` или пользовательскую настройку
`cmake.configureSettings.CMAKE_TOOLCHAIN_FILE` путь к vcpkg toolchain выше.
Не сохраняйте персональные абсолютные пути в общие настройки репозитория.
