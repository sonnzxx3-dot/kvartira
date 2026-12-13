#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "Interaction/KvInteractable.h"
#include "KvInteractableActor.generated.h"

class AKvCharacter;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKvInteracted, AKvCharacter*, Who);

/**
 * Базовый интерактивный объект: дверь, часы, выключатель, записка, зеркало, стена.
 * Всё поведение задаётся в Blueprint-наследнике через событие OnInteracted.
 */
UCLASS(Blueprintable)
class KVARTIRA67_API AKvInteractableActor : public AActor, public IKvInteractable
{
	GENERATED_BODY()

public:
	AKvInteractableActor();

	// IKvInteractable
	virtual FText GetPromptText_Implementation() const override;
	virtual FVector GetInteractLocation_Implementation() const override;
	virtual bool CanInteract_Implementation(AKvCharacter* Who) const override;
	virtual void Interact_Implementation(AKvCharacter* Who) override;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Interact")
	FText PromptText = FText::FromString(TEXT("Взаимодействовать"));

	/** Если false — объект перестанет реагировать (например, дверь уже открыта). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Interact")
	bool bEnabled = true;

	/** Уникальный тег для сюжетной системы: clock_kitchen, mirror_bed, note, door_bedroom… */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Interact")
	FName StoryTag;

	UPROPERTY(BlueprintAssignable, Category = "Kvartira|Interact")
	FKvInteracted OnInteracted;

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Interact")
	USceneComponent* Root = nullptr;

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Interact")
	UStaticMeshComponent* Mesh = nullptr;
};
