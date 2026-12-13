#include "Horror/KvCreature.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"

#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

AKvCreature::AKvCreature()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(0.26f, 1.95f);
	GetCharacterMovement()->SetMovementMode(MOVE_None);

	// фигура не «вздрагивает» от капсулы — она приходит из тумана
	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	SetCanBeDamaged(false);

	Body = CreateDefaultSubobject<USkeletalMeshComponent>(TEXT("Body"));
	Body->SetupAttachment(GetCapsuleComponent());
	Body->SetRelativeLocation(FVector(0.f, 0.f, -1.95f));
	Body->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Body->SetCastShadow(true);
	Body->bCastHiddenShadow = true;

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void AKvCreature::BeginPlay()
{
	Super::BeginPlay();

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Story->Creature = this;
	}

	GetWorldTimerManager().SetTimer(PresenceTimer, this, &AKvCreature::TickPresence, 1.f / 30.f, true);
}

void AKvCreature::AppearAt(const FVector& Location, const FRotator& Rotation)
{
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorRotation(Rotation);
	BaseRotation = Rotation;

	bManifested = true;
	PresenceTime = 0.f;
	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);

	if (AppearMontage && Body && Body->GetAnimInstance())
	{
		Body->GetAnimInstance()->Montage_Play(AppearMontage);
	}

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->SetFear(FMath::Max(HS->GetFear(), 0.55f));
		HS->PlayWhisper(0.9f);
	}
}

void AKvCreature::Vanish()
{
	bManifested = false;
	bLeaning = false;
	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void AKvCreature::StepTowards(const FVector& TargetLocation)
{
	if (!bManifested) return;

	const FVector Dir = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) return;

	// ровно один шаг: сдвиг + поворот корпуса
	AddActorWorldOffset(Dir * 26.f, true);
	SetActorRotation(Dir.Rotation());
	BaseRotation = GetActorRotation();

	if (LeanMontage && Body && Body->GetAnimInstance())
	{
		Body->GetAnimInstance()->Montage_Play(LeanMontage);
	}
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayStinger();
	}
}

void AKvCreature::SetVisibleToPlayer(bool bVisible)
{
	SetActorHiddenInGame(!bVisible);
}

void AKvCreature::TickPresence(float DeltaSeconds)
{
	if (!bManifested) return;

	PresenceTime += DeltaSeconds;
	Phase += DeltaSeconds * IdleSwaySpeed;

	// едва заметное покачивание: живая фигура в темноте
	const float Sway = FMath::Sin(Phase) * IdleSwayAmplitude;
	const float Roll = FMath::Sin(Phase * 0.7f) * IdleSwayAmplitude * 0.4f;
	SetActorRotation(BaseRotation + FRotator(0.f, Sway, Roll));

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		if (Story->IsPeepholeOpen() && !bLeaning && PresenceTime > 6.0f)
		{
			bLeaning = true;
			StepTowards(GetActorLocation() + GetActorForwardVector() * PeepholeLeaningDistance);
		}
	}
}
