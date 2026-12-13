"""
Проверка проекта без редактора: нет ли пустых файлов, дублей UCLASS-имён,
и все ли .h с UCLASS имеют .generated.h последним include.
Запускается обычным python3.
"""
import glob, os, re, sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC = os.path.join(ROOT, "Source", "Kvartira67")

problems = []

headers = glob.glob(os.path.join(SRC, "Public", "**", "*.h"), recursive=True)
sources = glob.glob(os.path.join(SRC, "Private", "**", "*.cpp"), recursive=True)

uclasses = {}
for h in headers:
    txt = open(h, encoding="utf-8-sig").read()
    if "UCLASS(" in txt:
        m = re.search(r"class\s+\w*\s*(KVARTIRA67_API)\s+(\w+)", txt)
        if m:
            name = m.group(2)
            if name in uclasses:
                problems.append(f"дубль UCLASS {name}: {h} и {uclasses[name]}")
            uclasses[name] = h
        # generated.h должен идти последним include
        incs = re.findall(r'#include\s+"([^"]+)"', txt)
        if incs and not incs[-1].endswith(".generated.h"):
            problems.append(f"{h}: .generated.h не последний include ({incs[-1]})")
        if not any(i.endswith(".generated.h") for i in incs):
            problems.append(f"{h}: нет .generated.h при UCLASS")

for f in headers + sources:
    if os.path.getsize(f) == 0:
        problems.append(f"пустой файл: {f}")

# UFUNCTION в интерфейсе должен быть BlueprintNativeEvent/BlueprintCallable
iface = os.path.join(SRC, "Public", "Interaction", "KvInteractable.h")
if os.path.exists(iface):
    txt = open(iface, encoding="utf-8-sig").read()
    if "BlueprintNativeEvent" not in txt:
        problems.append("KvInteractable.h: интерфейс без BlueprintNativeEvent")

# --- СЕКЦИИ ДОСТУПА ---------------------------------------------------
# Дважды подряд в этом проекте метод, который зовут СНАРУЖИ, оказывался
# в protected: сначала WhisperFrom (не собрался бы из AKvCreature), потом
# AbortPeepholeView и IsPeepholeBlending (не собрались бы из AKvPeepholeActor).
# Обе ошибки — не логические, а чисто «дописал рядом с protected-блоком».
# Ловим их статически: для каждого объявленного метода смотрим секцию,
# в которой он лежит, и ищем вызовы через «->» в чужих файлах.
def _strip_comments(t):
    t = re.sub(r'"(?:\\.|[^"\\])*"', '""', t)
    t = re.sub(r'//.*', '', t)
    t = re.sub(r'/\*.*?\*/', '', t, flags=re.S)
    return t

declared = {}   # имя метода -> (секция, файл, класс)
for h in headers:
    raw = open(h, encoding="utf-8-sig").read()
    txt = _strip_comments(raw)
    # имя класса из UCLASS-заголовка
    mcls = re.search(r"class\s+\w*\s*KVARTIRA67_API\s+(\w+)", txt)
    cls = mcls.group(1) if mcls else None
    # идём по файлу и запоминаем текущую секцию
    section = "private"          # до первого спецификатора в class — private
    for line in txt.splitlines():
        ls = line.strip()
        if re.match(r'^(public|protected|private)\s*:', ls):
            section = ls.split(':')[0]
            continue
        if section not in ("protected", "private"):
            continue
        # объявление метода: тип, имя, (
        if cls and '(' in ls and ')' in ls and '=' not in ls:
            mm = re.match(r'^(?:virtual\s+|static\s+|FORCEINLINE\s+)*[\w:<>,\*&\s]+?(\w+)\s*\(', ls)
            if mm:
                name = mm.group(1)
                if name in ("if", "for", "while", "switch", "return", "sizeof"):
                    continue
                if name.startswith("~"):
                    continue
                declared.setdefault(name, (section, h, cls))

# вызовы через «->» из других файлов
callers = {}
for f in headers + sources:
    txt = _strip_comments(open(f, encoding="utf-8-sig").read())
    for name in re.findall(r'->(\w+)\s*\(', txt):
        callers.setdefault(name, set()).add(f)

for name, (section, h, cls) in sorted(declared.items()):
    if name not in callers:
        continue
    # файл объявления самого класса не считаем «внешним», если класс
    # вызван из своего же .cpp — но по «->» обычно зовут чужой объект
    external = [f for f in callers[name] if os.path.basename(f) not in
                (os.path.basename(h), os.path.basename(h).replace('.h', '.cpp'))]
    if external:
        short = ", ".join(sorted(os.path.basename(f) for f in external)[:3])
        problems.append(
            f"{cls}::{name} лежит в {section}, но зовётся снаружи из {short} — ошибка доступа")

print(f"заголовков: {len(headers)}, исходников: {len(sources)}, UCLASS: {len(uclasses)}")
if problems:
    print("ПРОБЛЕМЫ:")
    for p in problems: print("  -", p)
    sys.exit(1)
print("ПРОЕКТ КОНСИСТЕНТЕН")
