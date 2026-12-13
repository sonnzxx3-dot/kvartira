#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KvAtmosphere.generated.h"

class UExponentialHeightFogComponent;
class UPostProcessComponent;
class UDirectionalLightComponent;
class AKvFlickerLight;

/**
 * Атмосфера «ночи в панельке»: туман с пылью, холодный лунный свет из окон,
 * пост-процесс с плёночным зерном и виньеткой. Плотность и цвет едут вместе с сюжетом:
 * чем ближе полночь, тем гуще воздух и глуше фонарь на площадке.
 */
UCLASS()
class KVARTIRA67_API AKvAtmosphere : public AActor
{
	GENERATED_BODY()

public:
	AKvAtmosphere();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/** Вызывается сюжетом: 0 — начало, 1 — почти полночь. */
	UFUNCTION(BlueprintCallable) void SetDread(float Amount);

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Air") UExponentialHeightFogComponent* Fog = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Air") UPostProcessComponent* PostProcess = nullptr;
	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Light") UDirectionalLightComponent* Moon = nullptr;
	/** Слабый заполняющий свет без теней: чтобы тёмные комнаты читались. */
	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Light") UDirectionalLightComponent* Fill = nullptr;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Air") float BaseFogDensity = 0.012f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Air") float DreadFogDensity = 0.040f;

protected:
	float Dread = 0.f;
	float TargetDread = 0.f;
};
