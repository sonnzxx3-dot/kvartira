#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KvCreature.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;
class UAnimMontage;

/**
 * «Фигура» — то, что стоит на площадке и смотрит в глазок.
 *
 * Меша в проекте нет, поэтому силуэт собран процедурно: вытянутое тело, узкие плечи,
 * голова чуть набок, длинные руки. Тёмный матовый материал, лёгкое покачивание —
 * и в темноте это читается как человек, которого там быть не должно.
 */
UCLASS()
class KVARTIRA67_API AKvCreature : public ACharacter
{
	GENERATED_BODY()

public:
	AKvCreature();

	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable) void AppearAt(const FVector& Location, const FRotator& Rotation);
	UFUNCTION(BlueprintCallable) void Vanish();
	UFUNCTION(BlueprintCallable) void StepTowards(const FVector& TargetLocation);

	UFUNCTION(BlueprintCallable) void SetVisibleToPlayer(bool bVisible);
	UFUNCTION(BlueprintPure) bool IsManifested() const { return bManifested; }

	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float IdleSwayAmplitude = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float IdleSwaySpeed = 0.35f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float PeepholeLeaningDistance = 35.f;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") UAnimMontage* LeanMontage = nullptr;

protected:
	void BuildSilhouette();
	void TickPresence();

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Creature") USceneComponent* FigureRoot = nullptr;

	bool bManifested = false;
	bool bLeaning = false;
	float Phase = 0.f;
	float PresenceTime = 0.f;

	/**
	 * Материализация: 0 — полностью прозрачна, 1 — плотная.
	 * Раньше фигура возникала переключением SetActorHiddenInGame(false)
	 * в одном кадре — на ключевом моменте игры это читается как
	 * «включили спрайт», а не как «оно появилось».
	 */
	float ManifestAlpha = 0.f;
	/** За сколько секунд фигура набирает плотность. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float ManifestDuration = 1.1f;
	FRotator BaseRotation;
	FTimerHandle PresenceTimer;
};
