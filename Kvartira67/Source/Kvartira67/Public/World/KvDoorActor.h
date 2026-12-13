#pragma once

#include "CoreMinimal.h"
#include "Interaction/KvInteractableActor.h"
#include "KvDoorActor.generated.h"

class UStaticMeshComponent;

/**
 * Дверь на шарнире. Открывается по E, тянет звук, может быть заперта,
 * а может — как входная — не поддаваться до финала.
 */
UCLASS(Blueprintable)
class KVARTIRA67_API AKvDoorActor : public AKvInteractableActor
{
	GENERATED_BODY()

public:
	AKvDoorActor();

	virtual void BeginPlay() override;
	virtual void Interact_Implementation(AKvCharacter* Who) override;
	virtual FText GetPromptText_Implementation() const override;
	/** Полотно — реальная цель луча: корень двери стоит на полу, а ручка — на 1.1 м. */
	virtual FVector GetInteractLocation_Implementation() const override;

	UFUNCTION(BlueprintCallable) void SetOpen(bool bNewOpen, bool bInstant = false);
	UFUNCTION(BlueprintCallable) void ToggleOpen();

	UFUNCTION(BlueprintPure) bool IsOpen() const { return bOpen; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") bool bLocked = false;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") bool bStartOpen = false;
	/** Угол открытия в градусах; отрицательный — в другую сторону. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") float OpenAngle = 88.f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") float OpenSpeed = 2.4f;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") bool bSlam = false;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") FText LockedText = FText::FromString(TEXT("Заперто"));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") FText OpenPrompt = FText::FromString(TEXT("Открыть дверь"));
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Door") FText ClosePrompt = FText::FromString(TEXT("Закрыть дверь"));

	/** Петля: вращается она, полотно смещено от неё на половину ширины. */
	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Door") USceneComponent* Hinge = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Door") UStaticMeshComponent* Leaf = nullptr;

protected:
	void TickDoor(float DeltaSeconds);

	FRotator ClosedRotation;
	FRotator TargetRotation;
	bool bOpen = false;
	FTimerHandle TickHandle;
};
