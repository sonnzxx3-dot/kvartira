#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "KvInputConfig.generated.h"

/**
 * Настройки управления.
 *
 * ВАЖНО ПО ПРИЧИНЕ ПЕРЕПИСИ: раньше здесь создавались UInputAction и
 * UInputMappingContext в рантайме через NewObject + MapKey. Это внутренний
 * API Enhanced Input, и он ломает сборку на 5.8 (прямое присваивание
 * ValueType, MapKey с late-bound сигнатурой).
 *
 * Теперь управление идёт через классический UInputComponent —
 * BindAxisKey/BindAction. Он не требует ни одного ассета, работает во всех
 * версиях UE и нечего не ломает при апгрейде.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Квартира 67"))
class KVARTIRA67_API UKvInputConfig : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Множитель чувствительности мыши. */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	float MouseSensitivity = 1.0f;

	/** Инвертировать вертикальный взгляд. */
	UPROPERTY(Config, EditAnywhere, Category = "Input")
	bool bInvertLookY = false;
};
