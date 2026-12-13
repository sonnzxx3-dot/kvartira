#pragma once

#include "CoreMinimal.h"
#include "KvTypes.generated.h"

/** Сюжетный акт. Совпадает с фазами веб-среза: 0 — пробуждение, 4 — почти полночь. */
UENUM(BlueprintType)
enum class EKvChapter : uint8
{
	Wake        UMETA(DisplayName = "Пробуждение"),
	FirstKnock  UMETA(DisplayName = "Первый стук"),
	Peephole    UMETA(DisplayName = "Глазок"),
	Mirror      UMETA(DisplayName = "Зеркало"),
	Finale      UMETA(DisplayName = "Финал")
};

UENUM(BlueprintType)
enum class EKvEnding : uint8
{
	None    UMETA(DisplayName = "Нет"),
	Loop    UMETA(DisplayName = "Петля"),
	Dark    UMETA(DisplayName = "Темнота"),
	Vera    UMETA(DisplayName = "Вера")
};

/** Запись в дневнике героя (правая панель HUD). */
USTRUCT(BlueprintType)
struct FKvTask
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FName Id;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Text;
	UPROPERTY(BlueprintReadWrite) bool bDone = false;
	UPROPERTY(BlueprintReadWrite) bool bHidden = false;

	FKvTask() = default;
	FKvTask(FName InId, const FText& InText) : Id(InId), Text(InText) {}
};

/** Одна реплика субтитра: текст + длительность. */
USTRUCT(BlueprintType)
struct FKvLine
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite) FText Text;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) float Duration = 4.6f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite) bool bItalic = false;
};

/** Куда можно взаимодействовать. */
UENUM(BlueprintType)
enum class EKvInteractKind : uint8
{
	Generic,
	Door,
	Clock,
	Peephole,
	Mirror,
	LightSwitch,
	Note,
	Entrance,
	Object
};
