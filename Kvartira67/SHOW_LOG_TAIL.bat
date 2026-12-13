@echo off
chcp 65001 >nul
setlocal EnableDelayedExpansion

REM ===================================================================
REM  Показывает КОНЕЦ последнего лога UnrealBuildTool.
REM  Ничего не собирает — просто читает готовый файл.
REM  Запускай двойным кликом в любой папке.
REM ===================================================================

echo.
echo ============================================================
echo  Последний лог UnrealBuildTool
echo ============================================================
echo.

set "LOG=%LOCALAPPDATA%\UnrealBuildTool\Log.txt"

if not exist "%LOG%" (
  echo Лог не найден по пути:
  echo   %LOG%
  echo.
  echo Возможные причины:
  echo  - ты ни разу не собирал проект на этой машине;
  echo  - лог переименован в Log-backup-*.txt.
  echo.
  echo Ищу резервные копии...
  dir /b /o-d "%LOCALAPPDATA%\UnrealBuildTool\Log-backup-*.txt" 2>nul
  echo.
  pause
  exit /b 1
)

echo Файл: %LOG%
for %%A in ("%LOG%") do echo Размер: %%~zA байт   Изменён: %%~tA
echo.

echo ============================================================
echo  СТРОКИ С ОШИБКАМИ
echo ============================================================
findstr /i /c:": error C" /c:": error LNK" /c:": fatal error" /c:": error UHT" /c:"Error: " /c:"error :" /c:"Unhandled Exception" /c:"BuildException" "%LOG%"
if errorlevel 1 (
  echo.
  echo   Строк с явной ошибкой не найдено.
  echo   Смотри хвост лога ниже — возможно, сборка ещё шла
  echo   или UBT упал без текста ошибки.
)

echo.
echo ============================================================
echo  ПОСЛЕДНИЕ 60 СТРОК ЛОГА
echo ============================================================
REM Признак того, что лог читали во время сборки или сборка оборвалась.
findstr /c:"All processes queued" /c:"Compiling C++ source code" "%LOG%" >nul
if not errorlevel 1 (
  echo.
  echo   ВНИМАНИЕ: лог заканчивается на этапе компиляции.
  echo   Значит он НЕПОЛНЫЙ: либо сборка ещё шла, когда его открыли,
  echo   либо она была прервана.
  echo   Нужно запустить BUILD_NOW.bat и ДОЖДАТЬСЯ конца.
  echo.
)
powershell -NoProfile -Command "Get-Content -LiteralPath '%LOG%' -Tail 60"

echo.
echo ============================================================
echo  Готово.
echo.
echo  Пришли мне всё, что выше: строки с error и хвост.
echo ============================================================
echo.
pause
