#pragma once

#include "CoreMinimal.h"
#include "Interaction/KvInteractableActor.h"
#include "KvPeepholeActor.generated.h"

class USceneComponent;
class UCameraComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 * Глазок входной двери. По E камера подъезжает к двери, поле зрения сужается,
 * весь кадр обрастает круглой виньеткой, а в подъезде ждёт фигура.
 */
UCLASS(Blueprintable)
class KVARTIRA67_API AKvPeepholeActor : public AKvInteractableActor
{
	GENERATED_BODY()

public:
	AKvPeepholeActor();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void Interact_Implementation(AKvCharacter* Who) override;
	virtual FText GetPromptText_Implementation() const override;
	virtual FVector GetInteractLocation_Implementation() const override;

	UFUNCTION(BlueprintCallable) void LookIn(AKvCharacter* Who);
	UFUNCTION(BlueprintCallable) bool IsLooking() const { return bLooking; }
	UFUNCTION(BlueprintCallable) void PullBack();

	/**
	 * Мгновенно закрыть глазок, БЕЗ обратного перелёта камеры.
	 * Нужно только при рестарте: там героя сразу телепортирует в спальню,
	 * и плавный перелёт превратился бы в двойной рывок.
	 */
	UFUNCTION(BlueprintCallable) void ForceClose();
	UFUNCTION(BlueprintPure) float GetPeepholeFov() const;

	/** Точка глаза снаружи двери, где появляется фигура. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Peephole")
	FTransform StairwellSpawn;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Peephole")
	float PeepholeFov = 92.f;

	/** Лёгкое дыхание оптики: глазок «живой». */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Peephole")
	float SwayAmplitude = 0.35f;

	/** Куда смотрит глазок: в мире +Y (на лестничную клетку), если дверь на север. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Peephole") float EyeYaw = 90.f;

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Peephole") USceneComponent* EyeAnchor = nullptr;

	/** Состояние для HUD: круглый глазок рисуется Blueprint-ом HUD. */
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Peephole") bool bViewActive = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Peephole") float ViewAlpha = 0.f;

protected:
	bool bLooking = false;
	float LookTime = 0.f;
	/**
	 * Состояние «до глазка» целиком лежит на персонаже (PrePeepholeTransform
	 * в AKvCharacter). Здесь дублировать его не нужно: три поля годами
	 * копились, но ни разу не читались — только (void)-заглушки от warning'ов.
	 */
};
