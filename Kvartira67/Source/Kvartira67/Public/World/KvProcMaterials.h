#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "KvProcMaterials.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

/** Тёплая палитра среза: охристые обои, тёмный паркет, зелёный линолеум кухни.
 *  UENUM объявлен на файловом уровне: UnrealHeaderTool не поддерживает enum внутри класса. */
UENUM()
enum class EKvPalette : uint8
{
	WallHall,
	WallBedroom,
	WallKitchen,
	Parlor,     // паркет
	Linoleum,   // кухня
	Tile,       // ванная
	Concrete,   // площадка
	Door,
	DoorEntrance,
	Ceiling
};

/**
 * Материалы квартиры без Content-ассетов.
 *
 * Если в проекте есть /Game/Materials/M_Wall и т.п. — используются они.
 * Если нет, генерируются процедурные текстуры (обои с тиснением, паркет,
 * линолеум, плитка) и вешаются на дефолтный материал движка как параметры.
 */
UCLASS()
class KVARTIRA67_API UKvProcMaterials : public UObject
{
	GENERATED_BODY()

public:
	static UMaterialInterface* Get(EKvPalette Palette);
	static void ResetCache();

	/** Процедурная текстура: base-цвет, тёмный и светлый оттенок мотива. */
	static UTexture2D* MakeTexture(int32 TexSize, const FColor& Base, const FColor& Dark, const FColor& Light, int32 Kind, int32 Seed);

protected:
	static UMaterialInterface* TryLoadContentMaterial(EKvPalette Palette);
	static UMaterialInstanceDynamic* MakeDynamic(EKvPalette Palette);
	static UTexture2D* MakeSolid(const FColor& C);
};
