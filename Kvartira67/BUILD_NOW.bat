@echo off
chcp 65001 >nul
setlocal EnableDelayedExpansion

REM ===================================================================
REM  Собирает проект через UnrealBuildTool и показывает НАСТОЯЩИЕ
REM  ошибки компиляции (окно UE их скрывает).
REM  Положи в папку Kvartira67 рядом с Kvartira67.uproject.
REM ===================================================================

set "PROJECT=%~dp0Kvartira67.uproject"
set "OUT=%~dp0BUILD_ERRORS.txt"
set "PROJNAME=Kvartira67"

echo.
echo ============================================================
echo  Поиск Unreal Engine 5.8...
echo ============================================================

set "UE="
for %%D in (
  "C:\Program Files\Epic Games\UE_5.8"
  "D:\Program Files\Epic Games\UE_5.8"
  "D:\Epic Games\UE_5.8"
  "E:\Epic Games\UE_5.8"
  "C:\Epic Games\UE_5.8"
  "D:\UE_5.8"
  "C:\UE_5.8"
) do (
  if exist "%%~D\Engine\Build\BatchFiles\Build.bat" if not defined UE set "UE=%%~D"
)

if not defined UE (
  echo Движок не найден в стандартных путях.
  echo.
  echo Впиши путь установки UE 5.8 без кавычек и нажми Enter.
  echo Пример: D:\Epic Games\UE_5.8
  echo.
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

REM ===================================================================
REM  Чистим старые артефакты: после смены состава модулей старый
REM  Intermediate содержит манифест от прошлой конфигурации, и UHT
REM  падает на нём.
REM ===================================================================
echo Чищу Binaries и Intermediate...
if exist "%~dp0Binaries"     rmdir /s /q "%~dp0Binaries"
if exist "%~dp0Intermediate" rmdir /s /q "%~dp0Intermediate"
if exist "%~dp0Saved"        rmdir /s /q "%~dp0Saved"
if exist "%~dp0.vs"          rmdir /s /q "%~dp0.vs"
if exist "%~dp0*.sln"        del /q "%~dp0*.sln" >nul 2>&1
echo Готово.
echo.

echo ============================================================
echo  Сборка Kvartira67Editor Win64 Development
echo  Это займёт несколько минут. Не закрывай окно.
echo ============================================================
echo.

call "%UE%\Engine\Build\BatchFiles\Build.bat" %PROJNAME%Editor Win64 Development -project="%PROJECT%" -waitmutex -NoHotReload > "%OUT%" 2>&1
set "RESULT=%ERRORLEVEL%"

echo.
echo ============================================================
if "%RESULT%"=="0" (
  echo  СБОРКА УСПЕШНА.
  echo  Открой Kvartira67.uproject
) else (
  echo  СБОРКА УПАЛА. Код: %RESULT%
  echo.
  echo  ---- НАСТОЯЩИЕ СТРОКИ С ОШИБКАМИ ----
  echo.
  REM Ищем только то, что действительно является ошибкой.
  REM НЕ используем слово "error" в одиночку: оно ловит -WarningsAsErrors.
  findstr /i /c:": error C" /c:": error LNK" /c:": fatal error" /c:": error UHT" /c:"Error: " /c:"error :" "%OUT%"
  echo.
  echo  ---- ПОСЛЕДНИЕ 40 СТРОК ЛОГА ----
  echo.
  powershell -NoProfile -Command "Get-Content -Path '%OUT%' -Tail 40" 2>nul
  echo.
  echo  ---------------------------------
)
echo ============================================================
echo.
echo Полный лог: %OUT%
echo.
start "" notepad "%OUT%"
pause
