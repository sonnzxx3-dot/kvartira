#include "World/KvDoorActor.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"

#include "Components/StaticMeshComponent.h"
#include "Kismet/KismetMathLibrary.h"

AKvDoorActor::AKvDoorActor()
{
	PrimaryActorTick.bCanEverTick = true;

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	Hinge->SetupAttachment(Root);
	// Петля наверху, как у настоящей двери: 197 см от пола.
	Hinge->SetRelativeLocation(FVector(0.f, 0.f, 197.f));

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Hinge);
	Leaf->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Leaf->SetCollisionResponseToAllChannels(ECR_Block);
	Leaf->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AKvDoorActor::BeginPlay()
{
	Super::BeginPlay();

	ClosedRotation = Hinge->GetRelativeRotation();
	bOpen = bStartOpen;
	TargetRotation = bOpen ? ClosedRotation + FRotator(0.f, OpenAngle, 0.f) : ClosedRotation;
	Hinge->SetRelativeRotation(TargetRotation);

	PromptText = bOpen ? ClosePrompt : OpenPrompt;
}

FVector AKvDoorActor::GetInteractLocation_Implementation() const
{
	// Середина полотна: так луч из глаз (1.65 м) попадает в дверь, даже если она
	// стоит вплотную и корень актора утоплен в пол.
	return Leaf ? Leaf->GetComponentLocation() : GetActorLocation() + FVector(0.f, 0.f, 110.f);
}

FText AKvDoorActor::GetPromptText_Implementation() const
{
	if (bLocked) return LockedText;
	return bOpen ? ClosePrompt : OpenPrompt;
}

void AKvDoorActor::Interact_Implementation(AKvCharacter* Who)
{
	if (bLocked)
	{
		// Сюжет ДОЛЖЕН узнать о попытке, даже если дверь не поддалась.
		// Раньше здесь стоял голый return, и ветка door_entrance в
		// HandleInteraction — тост «Дверь не поддаётся» плюс страх +0.15
		// за каждую попытку — не выполнялась НИ РАЗУ. Игрок дёргал ручку,
		// слышал звук и не получал ни строчки текста.
		//
		// Теперь вызываем HandleInteraction напрямую: ToggleOpen по-прежнему
		// не трогаем, полотно остаётся закрытым.
		if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
		{
			Story->HandleInteraction(StoryTag, Who);
		}
		return;
	}

	ToggleOpen();
	Super::Interact_Implementation(Who);
}

void AKvDoorActor::ToggleOpen()
{
	SetOpen(!bOpen);

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayDoorSwing(GetActorLocation(), bSlam);
	}
}

void AKvDoorActor::SetOpen(bool bNewOpen, bool bInstant)
{
	bOpen = bNewOpen;
	PromptText = bOpen ? ClosePrompt : OpenPrompt;
	TargetRotation = ClosedRotation + (bOpen ? FRotator(0.f, OpenAngle, 0.f) : FRotator::ZeroRotator);
	if (bInstant)
	{
		Hinge->SetRelativeRotation(TargetRotation);
	}
}

void AKvDoorActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	const FRotator Cur = Hinge->GetRelativeRotation();
	if (Cur.Equals(TargetRotation, 0.15f)) return;

	const FRotator Next = FMath::RInterpTo(Cur, TargetRotation, DeltaSeconds, OpenSpeed * 2.2f);
	Hinge->SetRelativeRotation(Next);

	// лёгкий «скрип» в начале хода
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		if (!Cur.Equals(TargetRotation, 6.f))
		{
			HS->PlayDoorCreakTick(GetActorLocation(), DeltaSeconds);
		}
	}
}
