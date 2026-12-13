#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KvCreature.generated.h"

class USkeletalMeshComponent;
class UAnimMontage;

/**
 * «Фигура». Высокая, тонкая, стоит на площадке и смотрит в глазок.
 * Не гоняется за игроком: её роль — присутствие. В финале — единственный шаг в квартиру.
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

	/** Медленное «дыхание» корпуса, когда фигура замерла. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float IdleSwayAmplitude = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float IdleSwaySpeed = 0.35f;

	/** Как близко к глазку фигура подходит. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") float PeepholeLeaningDistance = 0.35f;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") UAnimMontage* LeanMontage = nullptr;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Creature") UAnimMontage* AppearMontage = nullptr;

protected:
	UFUNCTION() void TickPresence(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Creature") USkeletalMeshComponent* Body = nullptr;

	bool bManifested = false;
	bool bLeaning = false;
	float Phase = 0.f;
	float PresenceTime = 0.f;
	FRotator BaseRotation;
	FTimerHandle PresenceTimer;
};
