# Как получить настоящую ошибку сборки

Окно «Kvartira67 could not be compiled. Try rebuilding from source manually»
ничего не говорит. Настоящая ошибка — в логе. Три способа, от простого к точному.

## 1. Скрипт (проще всего)

Запусти двойным кликом **`GET_BUILD_LOG.bat`** в корне проекта.
Он сам найдёт лог, скопирует его на рабочий стол как
`KVARTIRA_BUILD_LOG.txt` и покажет строки с ошибками.

## 1b. Вручную

Лог лежит в **LOCALAPPDATA**, а не в APPDATA. Это разные папки:

```
%LOCALAPPDATA%\UnrealBuildTool\Log.txt
```

Вставь путь в адресную строку Проводника. Если файла нет — попробуй:

```
%LOCALAPPDATA%\Unreal Engine\UnrealBuildTool\Log.txt
```

Та папка, где ты был на скриншоте (`AppData\Roaming\Unreal Engine\UnrealBuildTool`)
содержит только `BuildConfiguration.xml` — лога там не бывает.

В самом низу файла будет строка вида:

```
error C2027: use of undefined type 'UBoxComponent'
```

или

```
error LNK2019: unresolved external symbol ...
```

**Скопируй 10–20 последних строк с `error` и пришли мне.** Этого достаточно,
чтобы точно понять, что править.

## 2. Сборка из Visual Studio (покажет ошибку сразу)

1. ПКМ по `Kvartira67.uproject` → **Generate Visual Studio project files**
2. Открой появившийся `Kvartira67.sln`
3. Вверху выбери конфигурацию **Development Editor** и платформу **Win64**
4. Меню **Сборка → Сборка решения** (Ctrl+Shift+B)
5. Окно **Вывод** (View → Output) покажет ошибки с номерами строк

## 3. Командная строка (самый точный лог)

Открой **x64 Native Tools Command Prompt for VS 2022** и выполни:

```
"C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat" ^
  Kvartira67Editor Win64 Development ^
  -project="ПУТЬ\Kvartira67\Kvartira67.uproject" ^
  -waitmutex -NoHotReload
```

Путь к движку подставь свой (посмотри в Epic Games Launcher → UE 5.8 → ⋮ → Options).

## Что делать до этого

Устаревшие артефакты прошлых сборок — самая частая причина. Закрой редактор и удали:

```
Kvartira67\Binaries
Kvartira67\Intermediate
Kvartira67\Saved
Kvartira67\.vs
Kvartira67\Kvartira67.sln
```

`Source`, `Config` и `Content` **не трогай** — там весь код.

Потом снова открой `.uproject` → «Да» на пересборку.
