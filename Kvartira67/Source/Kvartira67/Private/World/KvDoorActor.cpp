#include "World/KvDoorActor.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"

#include "Components/StaticMeshComponent.h"
#include "Kismet/KismetMathLibrary.h"
#include "TimerManager.h"

AKvDoorActor::AKvDoorActor()
{
	PrimaryActorTick.bCanEverTick = false;

	Leaf = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Leaf"));
	Leaf->SetupAttachment(Root);
	Leaf->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	Leaf->SetCollisionResponseToAllChannels(ECR_Block);
	Leaf->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
}

void AKvDoorActor::BeginPlay()
{
	Super::BeginPlay();

	ClosedRotation = Leaf->GetRelativeRotation();
	bOpen = bStartOpen;
	TargetRotation = bOpen ? ClosedRotation + FRotator(0.f, OpenAngle, 0.f) : ClosedRotation;
	Leaf->SetRelativeRotation(TargetRotation);

	GetWorldTimerManager().SetTimer(TickHandle, this, &AKvDoorActor::TickDoor, 1.f / 60.f, true);
	PromptText = bOpen ? ClosePrompt : OpenPrompt;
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
		if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
		{
			Story->ShowToast(LockedText);
		}
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->PlayDoorRattle(GetActorLocation());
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
		Leaf->SetRelativeRotation(TargetRotation);
	}
}

void AKvDoorActor::TickDoor(float DeltaSeconds)
{
	const FRotator Cur = Leaf->GetRelativeRotation();
	if (Cur.Equals(TargetRotation, 0.15f)) return;

	const FRotator Next = FMath::RInterpTo(Cur, TargetRotation, DeltaSeconds, OpenSpeed * 2.2f);
	Leaf->SetRelativeRotation(Next);

	// лёгкий «скрип» в начале хода
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		if (!Cur.Equals(TargetRotation, 6.f))
		{
			HS->PlayDoorCreakTick(GetActorLocation(), DeltaSeconds);
		}
	}
}
