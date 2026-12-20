# Сборка

Проверенная конфигурация проекта — Windows, MinGW-w64 из MSYS2 UCRT64 и Winsock. Путь к компилятору записан в `.vscode/tasks.json`:

```text
C:\msys64\ucrt64\bin\g++.exe
```

Из корня репозитория приложение собирается командой:

```powershell
& 'C:\msys64\ucrt64\bin\g++.exe' -g src\main.cpp -o build\main.exe -lws2_32
```

Файл `src/main.cpp` подключает остальные header-only компоненты. Внешние C++ библиотеки не подключаются; `-lws2_32` линкует Winsock. Настроенная задача VS Code выполняет ту же сборку с дополнительным `-fdiagnostics-color=always`.

При сборке через MinGW наблюдается предупреждение:

```text
warning: ignoring '#pragma comment ' [-Wunknown-pragmas]
```

Оно относится к `#pragma comment(lib, "Ws2_32.lib")` в `Socket.hpp`; в командной строке библиотека всё равно указана явно параметром `-lws2_32`.

Команда проверена на текущей Windows-среде. Совместимость с Linux/macOS и другими компиляторами не подтверждалась.
