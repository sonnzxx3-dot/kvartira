#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "KvInteractable.generated.h"

class AKvCharacter;

UINTERFACE(MinimalAPI, Blueprintable)
class UKvInteractable : public UInterface
{
	GENERATED_BODY()
};

/**
 * Всё, с чем можно взаимодействовать по E.
 * Реализуется в C++ (AKvInteractableActor) и доступно из Blueprint.
 */
class KVARTIRA67_API IKvInteractable
{
	GENERATED_BODY()

public:
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Kvartira|Interact")
	FText GetPromptText() const;
	virtual FText GetPromptText_Implementation() const { return FText::GetEmpty(); }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Kvartira|Interact")
	FVector GetInteractLocation() const;
	virtual FVector GetInteractLocation_Implementation() const { return FVector::ZeroVector; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Kvartira|Interact")
	bool CanInteract(AKvCharacter* Who) const;
	virtual bool CanInteract_Implementation(AKvCharacter* Who) const { return true; }

	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Kvartira|Interact")
	void Interact(AKvCharacter* Who);
	virtual void Interact_Implementation(AKvCharacter* Who) {}
};
