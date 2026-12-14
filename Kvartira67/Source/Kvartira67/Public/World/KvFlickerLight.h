#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KvFlickerLight.generated.h"

class UPointLightComponent;

/**
 * Мигающая лампа: площадка, ночник, кухня.
 * Днём мирный тёплый свет, ближе к полуночи — с провалами.
 */
UCLASS()
class KVARTIRA67_API AKvFlickerLight : public AActor
{
	GENERATED_BODY()

public:
	AKvFlickerLight();

	virtual void Tick(float DeltaSeconds) override;

	UFUNCTION(BlueprintCallable) void SetFlickerAmount(float Amount) { FlickerAmount = FMath::Clamp(Amount, 0.f, 1.f); }

	/** Ритуал: свет гаснет. Запоминаем исходную яркость, иначе включить обратно нечем. */
	UFUNCTION(BlueprintCallable) void Blackout();
	UFUNCTION(BlueprintCallable) void RestoreBrightness();
	UFUNCTION(BlueprintPure) bool IsBlackedOut() const { return SavedIntensity > 0.f; }

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Light") UPointLightComponent* Light = nullptr;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Light") float BaseIntensity = 120.f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Light") float FlickerSpeed = 7.3f;
	/** Насколько глубоко свет проваливается: 0 — ровно, 1 — почти гаснет. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Light") float FlickerAmount = 0.25f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Light") bool bHasDropouts = false;

protected:
	float Phase = 0.f;
	float DropoutTimer = 0.f;
	float DropoutLeft = 0.f;
	/** Яркость до затемнения; 0 — лампа не гасилась. */
	float SavedIntensity = 0.f;
	float SavedFlicker = 0.22f;

	/**
	 * ПЛАВНОЕ ГАШЕНИЕ.
	 * Blackout() раньше делал BaseIntensity *= 0.04 в один кадр: свет
	 * выключался, как щёлканье тумблера. Но в тот же момент играет
	 * «вздох дома» — 2.2 секунды, 160 -> 38 Гц, и его замысел (см.
	 * MakeProceduralSound, случай 12) — «лампы умирают не мгновенно».
	 * Звук умирал медленно, свет — мгновенно: картинка и слух
	 * рассказывали разное об одном событии.
	 *
	 * Теперь затемнение идёт 2.2 с по экспоненте, а выход — вдвое
	 * короче: возврат света не должен быть таким же длинным, как
	 * уход, иначе игрок ждёт, пока «включится».
	 */
	float BlackoutAlpha = 0.f;        // 0 — свет есть, 1 — погашен
	float DropoutPhase = 0.f;         // блуждание лампы при гашении
	bool bRestoring = false;
};
