@echo off
chcp 65001 >nul
setlocal EnableDelayedExpansion

REM ===================================================================
REM  Собирает проект напрямую через UnrealBuildTool и показывает
REM  НАСТОЯЩИЕ ошибки компиляции (окно UE их скрывает).
REM  Положи этот файл в папку Kvartira67 (рядом с Kvartira67.uproject)
REM  и запусти двойным кликом.
REM ===================================================================

set "PROJECT=%~dp0Kvartira67.uproject"
set "OUT=%~dp0BUILD_ERRORS.txt"

echo.
echo ============================================================
echo  Поиск Unreal Engine 5.8...
echo ============================================================

REM Ищем движок по стандартным путям
set "UE="
for %%D in ("C:\Program Files\Epic Games\UE_5.8" "D:\Epic Games\UE_5.8" "C:\Epic Games\UE_5.8" "D:\UE_5.8" "C:\UE_5.8") do (
  if exist "%%~D\Engine\Build\BatchFiles\Build.bat" if not defined UE set "UE=%%~D"
)

if not defined UE (
  echo Движок не найден в стандартных путях.
  echo.
  echo Открой Epic Games Launcher -^> Unreal Engine 5.8 -^> стрелка рядом с "Запустить"
  echo -^> Options -^> там указан путь установки.
  echo.
  echo Впиши этот путь вручную (без кавычек) и нажми Enter:
  set /p UE=Путь: 
)

if not exist "%UE%\Engine\Build\BatchFiles\Build.bat" (
  echo.
  echo ОШИБКА: по пути "%UE%" нет Engine\Build\BatchFiles\Build.bat
  pause
  exit /b 1
)

echo Использую движок: %UE%
echo.
echo ============================================================
echo  Сборка Kvartira67Editor Win64 Development
echo  Это займёт несколько минут. Не закрывай окно.
echo ============================================================
echo.

call "%UE%\Engine\Build\BatchFiles\Build.bat" Kvartira67Editor Win64 Development -project="%PROJECT%" -waitmutex -NoHotReload > "%OUT%" 2>&1

set "RESULT=%ERRORLEVEL%"

echo.
echo ============================================================
if "%RESULT%"=="0" (
  echo  СБОРКА УСПЕШНА. Открой Kvartira67.uproject
) else (
  echo  СБОРКА УПАЛА с кодом %RESULT%
  echo.
  echo  ---- СТРОКИ С ОШИБКАМИ ----
  findstr /i /c:"error C" /c:"error LNK" /c:"error :" /c:"fatal error" "%OUT%"
  echo  ---------------------------
)
echo ============================================================
echo.
echo Полный лог сохранён:
echo   %OUT%
echo.
echo Открою его. Пришли мне строки с "error".
start "" notepad "%OUT%"
pause
