#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "KvApartmentSettings.generated.h"

/**
 * Настройки проекта «Квартира 67»: какой билдер квартиры использовать,
 * строить ли мир автоматически и с какого места начинать.
 * Правится в Project Settings → Game → Квартира 67.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Квартира 67"))
class KVARTIRA67_API UKvApartmentSettings : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	UPROPERTY(Config, EditAnywhere, Category = "Мир") bool bAutoBuildApartment = true;
	UPROPERTY(Config, EditAnywhere, Category = "Мир") TSoftClassPtr<class AKvApartmentBuilder> BuilderClass;
	UPROPERTY(Config, EditAnywhere, Category = "Мир") FVector PlayerStartLocation = FVector(415.f, 1110.f, 95.f);
	UPROPERTY(Config, EditAnywhere, Category = "Мир") FRotator PlayerStartRotation = FRotator(0.f, -90.f, 0.f);
};
