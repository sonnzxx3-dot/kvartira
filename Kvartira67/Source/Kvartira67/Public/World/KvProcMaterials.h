#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "KvProcMaterials.generated.h"

class UMaterialInstanceDynamic;
class UMaterialInterface;
class UTexture2D;

/**
 * Материалы квартиры без Content-ассетов.
 *
 * Если в проекте есть /Game/Materials/M_Wall и т.п. — используются они.
 * Если нет, генерируются процедурные текстуры (обои с тиснением, паркет,
 * линолеум, плитка) и вешаются на дефолтный материал движка как параметры.
 * Художественно это «серый ящик плюс», но квартира читается сразу.
 */
UCLASS()
class KVARTIRA67_API UKvProcMaterials : public UObject
{
	GENERATED_BODY()

public:
	/** Тёплая палитра среза: охристые обои, тёмный паркет, зелёный линолеум кухни. */
	UENUM()
	enum class EPalette : uint8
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

	static UMaterialInterface* Get(EPalette Palette);
	static void ResetCache();

	/** Процедурная текстура: base-цвет, тёмный и светлый оттенок мотива. */
	static UTexture2D* MakeTexture(int32 Size, const FColor& Base, const FColor& Dark, const FColor& Light, int32 Kind, int32 Seed);

protected:
	static UMaterialInterface* TryLoadContentMaterial(EPalette Palette);
	static UMaterialInstanceDynamic* MakeDynamic(EPalette Palette);
	static UTexture2D* MakeSolid(const FColor& C);
};
