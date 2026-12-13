#include "Horror/KvCreature.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Kvartira67.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "TimerManager.h"

AKvCreature::AKvCreature()
{
	PrimaryActorTick.bCanEverTick = false;

	GetCapsuleComponent()->InitCapsuleSize(0.26f, 1.95f);
	GetCapsuleComponent()->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	GetCharacterMovement()->SetMovementMode(MOVE_None);
	GetCharacterMovement()->GravityScale = 0.f;

	bUseControllerRotationYaw = false;
	AutoPossessAI = EAutoPossessAI::Disabled;
	SetCanBeDamaged(false);

	// Меш персонажа не нужен: силуэт собран из простых объёмов.
	if (USkeletalMeshComponent* Skel = GetMesh())
	{
		Skel->SetVisibility(false, true);
		Skel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	}

	FigureRoot = CreateDefaultSubobject<USceneComponent>(TEXT("FigureRoot"));
	FigureRoot->SetupAttachment(GetCapsuleComponent());

	SetActorHiddenInGame(true);
	SetActorEnableCollision(false);
}

void AKvCreature::BeginPlay()
{
	Super::BeginPlay();

	BuildSilhouette();

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Story->Creature = this;
	}

	GetWorldTimerManager().SetTimer(PresenceTimer, this, &AKvCreature::TickPresence, 1.f / 30.f, true);
}

void AKvCreature::BuildSilhouette()
{
	if (!FigureRoot || FigureRoot->GetNumChildrenComponents() > 0) return;

	UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	UStaticMesh* Sphere = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	if (!Cube) return;

	// почти чёрный матовый материал: силуэт должен быть тенью, а не человеком
	UMaterialInterface* Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	UMaterialInstanceDynamic* Dark = Base ? UMaterialInstanceDynamic::Create(Base, this) : nullptr;
	if (Dark)
	{
		Dark->SetVectorParameterValue(FName("Color"), FLinearColor(0.012f, 0.011f, 0.010f));
		Dark->SetVectorParameterValue(FName("BaseColor"), FLinearColor(0.012f, 0.011f, 0.010f));
	}

	auto Part = [&](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Loc, const FVector& Size) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, Name);
		C->SetupAttachment(FigureRoot);
		C->RegisterComponent();
		C->SetStaticMesh(Mesh ? Mesh : Cube);
		C->SetRelativeLocation(Loc);
		C->SetRelativeScale3D(Size);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		if (Dark) C->SetMaterial(0, Dark);
		return C;
	};

	// ноги, бёдра, торс — вытянутое тело, выше обычного человека
	Part(TEXT("LegL"), Cube, FVector(-11.f, 0.f, 42.f), FVector(0.13f, 0.15f, 0.84f));
	Part(TEXT("LegR"), Cube, FVector(11.f, 0.f, 42.f),  FVector(0.13f, 0.15f, 0.84f));
	Part(TEXT("Hips"), Cube, FVector(0.f, 0.f, 90.f),   FVector(0.30f, 0.20f, 0.26f));
	Part(TEXT("Torso"), Cube, FVector(0.f, 0.f, 136.f), FVector(0.34f, 0.22f, 0.66f));
	Part(TEXT("Shoulders"), Cube, FVector(0.f, 0.f, 172.f), FVector(0.46f, 0.22f, 0.16f));

	// шея и голова: чуть набок, как будто прислушивается
	Part(TEXT("Neck"), Cube, FVector(0.f, 0.f, 184.f), FVector(0.10f, 0.10f, 0.14f));
	UStaticMeshComponent* Head = Part(TEXT("Head"), Sphere, FVector(2.f, 0.f, 199.f), FVector(0.21f, 0.23f, 0.30f));
	if (Head) Head->SetRelativeRotation(FRotator(0.f, 0.f, 7.f));

	// руки слишком длинные — кисти ниже колен
	Part(TEXT("ArmL"), Cube, FVector(-27.f, 0.f, 128.f), FVector(0.09f, 0.10f, 0.74f));
	Part(TEXT("ArmR"), Cube, FVector(27.f, 0.f, 128.f),  FVector(0.09f, 0.10f, 0.78f));
}

void AKvCreature::AppearAt(const FVector& Location, const FRotator& Rotation)
{
	SetActorLocation(Location, false, nullptr, ETeleportType::TeleportPhysics);
	SetActorRotation(Rotation);
	BaseRotation = Rotation;

	bManifested = true;
	PresenceTime = 0.f;
	bLeaning = false;
	SetActorHiddenInGame(false);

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
}

void AKvCreature::StepTowards(const FVector& TargetLocation)
{
	if (!bManifested) return;

	const FVector Dir = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) return;

	// ровно один шаг: фигура не бежит — она сокращает расстояние, пока ты смотришь
	AddActorWorldOffset(Dir * 24.f, true);
	SetActorRotation(Dir.Rotation());
	BaseRotation = GetActorRotation();

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayStinger();
	}
}

void AKvCreature::SetVisibleToPlayer(bool bVisible)
{
	if (bVisible)
	{
		SetActorHiddenInGame(false);
		if (!bManifested)
		{
			bManifested = true;
			BaseRotation = GetActorRotation();
			PresenceTime = 0.f;
		}
	}
	else
	{
		SetActorHiddenInGame(true);
	}
}

void AKvCreature::TickPresence()
{
	if (!bManifested) return;

	const float Dt = 1.f / 30.f;
	PresenceTime += Dt;
	Phase += Dt * IdleSwaySpeed;

	// еле заметное покачивание. Человек так не стоит.
	const float Sway = FMath::Sin(Phase) * IdleSwayAmplitude;
	const float Roll = FMath::Sin(Phase * 0.7f) * IdleSwayAmplitude * 0.35f;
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
