#include "Interaction/KvInteractableActor.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"

#include "Components/StaticMeshComponent.h"

AKvInteractableActor::AKvInteractableActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);

	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Mesh->SetCollisionResponseToAllChannels(ECR_Ignore);
	Mesh->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

FText AKvInteractableActor::GetPromptText_Implementation() const
{
	return bEnabled ? PromptText : FText::GetEmpty();
}

FVector AKvInteractableActor::GetInteractLocation_Implementation() const
{
	// Bounds валидны только после регистрации меша; локация компонента — всегда.
	return Mesh ? Mesh->GetComponentLocation() : GetActorLocation();
}

bool AKvInteractableActor::CanInteract_Implementation(AKvCharacter* Who) const
{
	return bEnabled && Who != nullptr;
}

void AKvInteractableActor::Interact_Implementation(AKvCharacter* Who)
{
	if (!bEnabled) return;

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		if (!StoryTag.IsNone())
		{
			Story->HandleInteraction(StoryTag, Who);
		}
	}

	OnInteracted.Broadcast(Who);
}
