# Публичная сборка 1.2.10 / 1.2.9

Для публикации нативный модуль **пересобран из исходников той же версии** на MSVC 14.44 x64 (C++20, Release) с относительными путями к заголовкам OBS 33.0.3 и Qt 6.11.1. Исходная реализация таймера не менялась. Это устраняет попадание персональных путей сборочной машины в диагностические строки библиотек. Публичный DLL и EXE подписей не имеют; их SHA-256 отличается от локального выпуска.

Необходимы установленный Visual Studio 2022 Build Tools (C++, Windows SDK), совместимые libobs и obs-frontend-api, заголовки и импортные библиотеки Qt. Сторонний SDK не распространяется в этом репозитории. Для обычной сборки используйте [CMake-инструкцию](../source/README.md).

Для прямой сборки MSVC из x64 Native Tools при расположении SDK и исходного проекта рядом используйте относительные пути. Пример структуры среды:
- `sdk/obs/libobs`
- `sdk/obs/frontend/api`
- `sdk/imports` (obs.lib, obs-frontend-api.lib, obsconfig.h)
- `sdk/qt/include`, `sdk/qt/lib`
- `source/src`

```bat
cl /nologo /O2 /MD /std:c++20 /utf-8 /permissive- /Zc:__cplusplus /EHsc /DNDEBUG /DWIN32 /D_WINDOWS /DNOMINMAX /DQT_NO_KEYWORDS /I"sdk/imports" /I"sdk/obs/libobs" /I"sdk/obs/frontend/api" /I"sdk/qt/include" /I"sdk/qt/include/QtCore" /I"sdk/qt/include/QtGui" /I"sdk/qt/include/QtWidgets" /LD source/src/plugin.cpp source/src/render.cpp source/src/dock.cpp source/src/settings.cpp source/src/audio.cpp /link /OUT:StreamTimerHUD.dll /MACHINE:X64 /DYNAMICBASE /NXCOMPAT /HIGHENTROPYVA /DEBUG:NONE /OPT:REF /OPT:ICF sdk/imports/obs.lib sdk/imports/obs-frontend-api.lib sdk/qt/lib/Qt6Core.lib sdk/qt/lib/Qt6Gui.lib sdk/qt/lib/Qt6Widgets.lib winmm.lib
```

[Сборка установщика](../installer/BUILD.md) использует C launcher и внедрённый проверяемый пакет `payload.dat`. Для другой версии DLL нужно заново собрать ZIP, обновить размер и SHA-256 ZIP и DLL в installer.ps1, пересоздать payload, затем собрать EXE. Установщик узнаёт существующую поддерживаемую DLL по контрольной сумме и может обновить/удалить только его известные файлы после проверки.

## Проверки публичной сборки

- Нативный DLL скомпилирован заново без отладочного PDB; проверены импортируемые зависимости и экспортируемые функции OBS.
- Несколько проверок независимой логики таймера; реальная загрузка DLL с библиотеками OBS 33.0.3 в отдельном процессе и проверка пяти экспортов, без регистрации модуля в живой OBS.
- Изолированная проверка установщика на копии структуры portable OBS: обновление, удаление, подтверждение, SHA-256, резервные копии, отключённый модуль, сохранение чужих файлов и rollback.
- Изолированная отрисовка всех 4 режимов и обеих фаз Pomodoro; дополнительно в галерее проверенные снимки интерфейса и всех 12 тем из изолированных тестов текущего плагина.
- Ресурс EXE содержит точный payload, архив проверяется по SHA-256.

Проверки не включали изменение установленной OBS, активацию плагина в живом эфире или системных настроек. Сторонние зависимости OBS/Qt не встраиваются в DLL или установщик.
