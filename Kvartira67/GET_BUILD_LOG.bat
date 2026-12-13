@echo off
chcp 65001 >nul
setlocal

REM Ищем лог UnrealBuildTool. Он лежит в LOCALAPPDATA, а НЕ в APPDATA(Roaming).
set "LOG1=%LOCALAPPDATA%\UnrealBuildTool\Log.txt"
set "LOG2=%LOCALAPPDATA%\Unreal Engine\UnrealBuildTool\Log.txt"
set "LOG3=%APPDATA%\Unreal Engine\UnrealBuildTool\Log.txt"

set "SRC="
if exist "%LOG1%" set "SRC=%LOG1%"
if not defined SRC if exist "%LOG2%" set "SRC=%LOG2%"
if not defined SRC if exist "%LOG3%" set "SRC=%LOG3%"

echo.
echo ============================================
if not defined SRC (
  echo Лог не найден. Возможные причины:
  echo   - сборка ещё ни разу не запускалась
  echo   - логи лежат в другом месте
  echo.
  echo Поиск по всему профилю пользователя...
  echo ============================================
  for /f "delims=" %%F in ('dir /b /s "%LOCALAPPDATA%\..\UnrealBuildTool\Log.txt" 2^>nul') do set "SRC=%%F"
  if not defined SRC (
    echo Файл Log.txt не найден нигде в профиле.
    echo.
    echo Тогда сделай так: запусти сборку ещё раз, и СРАЗУ после ошибки
    echo запусти этот файл снова.
    echo.
    pause
    exit /b 1
  )
)

echo Найден лог:
echo   %SRC%
echo ============================================
echo.

REM Копируем на рабочий стол с понятным именем
set "DST=%USERPROFILE%\Desktop\KVARTIRA_BUILD_LOG.txt"
copy /y "%SRC%" "%DST%" >nul
if errorlevel 1 (
  echo Не удалось скопировать на рабочий стол.
  echo Открой файл вручную:
  echo   %SRC%
  pause
  exit /b 1
)

echo Готово. Копия лога:
echo   %DST%
echo.
echo Сейчас открою папку с файлом - пришли мне его.
echo.

REM Показываем последние строки с ошибками прямо здесь
echo ---------- СТРОКИ С ОШИБКАМИ ----------
findstr /i /c:"error" /c:"failed" /c:"ошибка" "%SRC%" | more +0
echo ---------------------------------------
echo.

explorer /select,"%DST%"
pause
