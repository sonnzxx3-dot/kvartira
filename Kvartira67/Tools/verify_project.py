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

print(f"заголовков: {len(headers)}, исходников: {len(sources)}, UCLASS: {len(uclasses)}")
if problems:
    print("ПРОБЛЕМЫ:")
    for p in problems: print("  -", p)
    sys.exit(1)
print("ПРОЕКТ КОНСИСТЕНТЕН")
