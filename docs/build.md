# Сборка RectQuantumWells

<a id="setup"></a>

## Установка и запуск

Понадобятся Git, CMake **3.24+**, компилятор с поддержкой C++20 и интернет для первой сборки. Манифест vcpkg задаёт Qt Base **6.11.2** и GoogleTest **1.14.0**. QCustomPlot **2.1.1** загружается при настройке сборки и проверяется по SHA-256. Команды сборки выполняются из корня проекта. Если vcpkg уже установлен, укажи путь к своей установке. [Манифест](../vcpkg.json)

### macOS

Установи инструменты Xcode через `xcode-select --install`. Если vcpkg ещё не установлен, выполни команды ниже.

```sh
mkdir -p "$HOME/tools"
git clone --branch 2026.10.16 https://github.com/microsoft/vcpkg.git "$HOME/tools/vcpkg"
"$HOME/tools/vcpkg/bootstrap-vcpkg.sh"
```

Собери и запусти приложение.

```sh
cmake -S . -B build/macos \
  -DCMAKE_TOOLCHAIN_FILE="$HOME/tools/vcpkg/scripts/buildsystems/vcpkg.cmake" \
  -DCMAKE_BUILD_TYPE=Release -DBUILD_UI=ON -DBUILD_TESTS=OFF
cmake --build build/macos --parallel
./build/macos/UI/QuantumWellsUI
```

### Windows x64

Установи Visual Studio 2022 Build Tools с компонентами **Desktop development with C++**, MSVC v143 и Windows SDK. Для первой установки vcpkg выполни в PowerShell команды ниже. [Инструменты MSVC](https://learn.microsoft.com/en-us/cpp/build/building-on-the-command-line?view=msvc-170#download-and-install-the-tools)

```powershell
New-Item -ItemType Directory -Force C:\dev | Out-Null
git clone --branch 2026.10.16 https://github.com/microsoft/vcpkg.git C:\dev\vcpkg
& 'C:\dev\vcpkg\bootstrap-vcpkg.bat'
```

Собери и запусти Release из PowerShell.

```powershell
cmake -S . -B build/windows -G "Visual Studio 17 2022" -A x64 `
  "-DCMAKE_TOOLCHAIN_FILE=C:/dev/vcpkg/scripts/buildsystems/vcpkg.cmake" `
  -DVCPKG_TARGET_TRIPLET=x64-windows -DBUILD_UI=ON -DBUILD_TESTS=OFF
cmake --build build/windows --config Release --parallel
.\build\windows\UI\Release\QuantumWellsUI.exe
```

Если Qt сообщает, что не может найти плагин `qwindows`, найди Release-файл `platforms\qwindows.dll` в `build/windows/vcpkg_installed/x64-windows`. Задай `$env:QT_PLUGIN_PATH` равным пути к каталогу, содержащему папку `platforms`, и запусти приложение снова. [Как Qt находит плагины](https://doc.qt.io/qt-6.11/deployment-plugins.html)

### CLion и уже установленный Qt

Открой проект в CLion, выбери профиль **Release** и цель **QuantumWellsUI**. Для сборки с vcpkg добавь в параметры CMake путь `-DCMAKE_TOOLCHAIN_FILE=<путь к vcpkg>/scripts/buildsystems/vcpkg.cmake`.

Если Qt 6 уже установлен системно, используй новый каталог сборки и опусти параметр `CMAKE_TOOLCHAIN_FILE`. Если CMake не нашёл Qt, укажи каталог его установки через `-DCMAKE_PREFIX_PATH=<путь к Qt>`. Для первой офлайн-сборки можно передать пути к имеющимся исходникам через `FETCHCONTENT_SOURCE_DIR_QCUSTOMPLOT` и `FETCHCONTENT_SOURCE_DIR_GOOGLETEST`.

<a id="windows-package"></a>

## Windows x64 для отправки

Сборка с профилем `Release` в macOS создаёт исполняемый файл формата Mach-O. Для Windows нужен отдельный Release для Windows x64. Сборку можно запустить с Mac внутри Windows или на удалённом Windows x64, например на GitHub Actions. Для удалённой сборки используется версия исходников, доступная runner. [Windows x64 на GitHub Actions](https://docs.github.com/en/actions/reference/runners/github-hosted-runners)

<a id="github-actions"></a>

### Сборка на GitHub Actions

[Windows Release](../.github/workflows/windows-release.yml) собирает `QuantumWellsUI.exe` для Windows x64 и упаковывает его с Qt, средой выполнения Microsoft Visual C++ и руководством по интерфейсу в установщик Inno Setup. Сценарий проверяет установку и удаление на Windows-раннере.

Чтобы собрать код из `feature`, зафиксируй текущие исходники, документацию и workflow. Затем выполни команды на Mac. Тег создаётся на текущем коммите.

```sh
git tag windows-v1.0.6
git push origin windows-v1.0.6
```

В GitHub открой **Actions → Windows Release**. После успешной сборки скачай **RectQuantumWells-Setup-x64.exe** и **RectQuantumWells-source** из блока **Artifacts**. Передай получателю установщик вместе с архивом исходников или ссылкой, по которой он сможет скачать исходники. [Уведомления о лицензиях](../NOTICE.md) · [Скачивание артефактов](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/download-workflow-artifacts)

На Windows запусти установщик и подтверди запрос администратора. После установки приложение появляется в меню «Пуск». Для удаления открой **Параметры → Приложения → Установленные приложения** и выбери **RectQuantumWells**.

Для ручного запуска кнопкой **Run workflow** файл workflow должен присутствовать в ветке по умолчанию. В меню кнопки можно выбрать ветку для сборки. [Ручной запуск](https://docs.github.com/en/actions/how-tos/manage-workflow-runs/manually-run-a-workflow)

### Сборка в Windows вручную

Если на Mac с Apple Silicon запущена Windows 11 Arm, выбери в Visual Studio компоненты компилятора для цели x64. Параметр `-A x64` указывает целевую архитектуру получателя. [MSVC на Windows Arm](https://learn.microsoft.com/en-us/visualstudio/install/visual-studio-on-arm-devices#native-development)

Этот вариант использует готовый комплект **Qt 6 MSVC 2022 64-bit** из Qt Online Installer. На Windows также нужны Visual Studio 2022 Build Tools с MSVC v143 для x64, Windows SDK и CMake 3.24+. Установленный Qt определяет путь `QT_KIT`. [Комплекты Qt для Windows](https://doc.qt.io/qt-6.11/windows.html)

Открой **Developer Command Prompt for VS 2022** в корне проекта и собери приложение. Замени путь к Qt на свой.

```bat
set "QT_KIT=C:\Qt\6.11.2\msvc2022_64"
set "BUILD_DIR=build\windows-package"
set "PACKAGE_DIR=%BUILD_DIR%\RectQuantumWells-win64"

pushd .
call "%QT_KIT%\bin\qtenv2.bat"
popd

cmake -S . -B "%BUILD_DIR%" -G "Visual Studio 17 2022" -A x64 ^
  "-DCMAKE_PREFIX_PATH=%QT_KIT%" -DBUILD_UI=ON -DBUILD_TESTS=OFF
cmake --build "%BUILD_DIR%" --config Release --target QuantumWellsUI --parallel
```

После успешной сборки скопируй `.exe` в отдельную папку и собери зависимости с помощью `windeployqt` из того же комплекта Qt. Инструмент кладёт рядом с программой нужные DLL и платформенный плагин `platforms\qwindows.dll`. [Развёртывание Qt на Windows](https://doc.qt.io/qt-6.11/windows-deployment.html)

```bat
mkdir "%PACKAGE_DIR%"
copy "%BUILD_DIR%\UI\Release\QuantumWellsUI.exe" "%PACKAGE_DIR%\"
"%QT_KIT%\bin\windeployqt.exe" --release --no-compiler-runtime "%PACKAGE_DIR%\QuantumWellsUI.exe"
```

На компьютере получателя нужен официальный **Microsoft Visual C++ Redistributable x64**. Проверь запуск `QuantumWellsUI.exe` из папки `build\windows-package\RectQuantumWells-win64` на чистой Windows с установленным Redistributable. [Visual C++ Redistributable](https://learn.microsoft.com/en-us/cpp/windows/latest-supported-vc-redist)

Заархивируй папку целиком. Из корня проекта это можно сделать в PowerShell.

```powershell
Compress-Archive -LiteralPath 'build/windows-package/RectQuantumWells-win64' `
  -DestinationPath 'build/windows-package/RectQuantumWells-win64.zip' -Force
```

Отправь `RectQuantumWells-win64.zip`. Получатель распаковывает архив и запускает `QuantumWellsUI.exe` внутри распакованной папки.

<a id="tests"></a>

## Тесты

Повтори конфигурацию и сборку с `-DBUILD_TESTS=ON`. Затем запусти CTest.

| Конфигурация | Команда |
| --- | --- |
| macOS | `ctest --test-dir build/macos --output-on-failure` |
| Windows Release | `ctest --test-dir build/windows -C Release --output-on-failure` |
| Только ядро | При конфигурации укажи `-DBUILD_UI=OFF -DBUILD_TESTS=ON`, затем запусти CTest в выбранном каталоге сборки |
