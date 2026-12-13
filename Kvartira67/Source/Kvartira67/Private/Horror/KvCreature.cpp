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

	GetCapsuleComponent()->InitCapsuleSize(30.f, 104.f);  // фигура выше человека: ~2.1 м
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
	// Капсула висит центром на 104 см над актором, а части силуэта считаются ОТ ПОЛА.
	// Без этого смещения фигура стоит в воздухе на метр.
	FigureRoot->SetRelativeLocation(FVector(0.f, 0.f, -104.f));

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

	GetWorld()->GetTimerManager().SetTimer(PresenceTimer, this, &AKvCreature::TickPresence, 1.f / 30.f, true);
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
		Dark->SetVectorParameterValue(FName("Color"), FLinearColor(0.030f, 0.028f, 0.026f));
		Dark->SetVectorParameterValue(FName("BaseColor"), FLinearColor(0.030f, 0.028f, 0.026f));
	}

	// Имя параметра НЕ Mesh: в ACharacter есть член Mesh (USkeletalMeshComponent*),
	// и затенение его в лямбде в UE 5.8 = ошибка компиляции.
	auto Part = [&](const TCHAR* PartName, UStaticMesh* UseMesh, const FVector& Loc, const FVector& ScaleUu) -> UStaticMeshComponent*
	{
		UStaticMeshComponent* C = NewObject<UStaticMeshComponent>(this, PartName);
		C->SetupAttachment(FigureRoot);
		C->RegisterComponent();
		C->SetStaticMesh(UseMesh ? UseMesh : Cube);
		C->SetRelativeLocation(Loc);
		C->SetRelativeScale3D(ScaleUu);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		C->SetCastShadow(true);
		if (Dark) C->SetMaterial(0, Dark);
		return C;
	};

	// Силуэт в САНТИМЕТРАХ. Кубик движка — 100 uu, значит масштаб 0.14 даёт 14 см.
	// Фигура ~2.1 м: вытянутый торс, узкие плечи, кисти ниже колен.
	auto PartCm = [&](const TCHAR* PartName, UStaticMesh* UseMesh, const FVector& LocCm, const FVector& SizeCm) -> UStaticMeshComponent*
	{
		return Part(PartName, UseMesh, LocCm, SizeCm / 100.f);
	};

	PartCm(TEXT("LegL"), Cube, FVector(-13.f, 0.f, 45.f),  FVector(14.f, 16.f, 90.f));
	PartCm(TEXT("LegR"), Cube, FVector(13.f, 0.f, 45.f),   FVector(14.f, 16.f, 90.f));
	PartCm(TEXT("Hips"), Cube, FVector(0.f, 0.f, 96.f),    FVector(32.f, 21.f, 28.f));
	PartCm(TEXT("Torso"), Cube, FVector(0.f, 0.f, 145.f),  FVector(36.f, 23.f, 70.f));
	PartCm(TEXT("Shoulders"), Cube, FVector(0.f, 0.f, 182.f), FVector(48.f, 23.f, 17.f));

	// шея и голова: чуть набок, как будто прислушивается
	PartCm(TEXT("Neck"), Cube, FVector(0.f, 0.f, 195.f), FVector(11.f, 11.f, 15.f));
	UStaticMeshComponent* Head = PartCm(TEXT("Head"), Sphere, FVector(2.f, 0.f, 210.f), FVector(22.f, 24.f, 32.f));
	if (Head) Head->SetRelativeRotation(FRotator(0.f, 0.f, 7.f));

	// руки слишком длинные — кисти ниже колен
	PartCm(TEXT("ArmL"), Cube, FVector(-29.f, 0.f, 136.f), FVector(10.f, 11.f, 79.f));
	PartCm(TEXT("ArmR"), Cube, FVector(29.f, 0.f, 136.f),  FVector(10.f, 11.f, 83.f));
}

void AKvCreature::AppearAt(const FVector& Location, const FRotator& Rotation)
{
	// Location — точка НА ПОЛУ. Капсула персонажа ставится центром, поэтому поднимаем
	// на её полувысоту: иначе фигура окажется по колено (а то и по грудь) в полу.
	const float HalfHeight = GetCapsuleComponent() ? GetCapsuleComponent()->GetScaledCapsuleHalfHeight() : 104.f;
	SetActorLocation(Location + FVector(0.f, 0.f, HalfHeight), false, nullptr, ETeleportType::TeleportPhysics);
	SetActorRotation(Rotation);
	BaseRotation = Rotation;

	bManifested = true;
	PresenceTime = 0.f;
	bLeaning = false;
	// Начинаем с нуля плотности и растим в TickPresence.
	ManifestAlpha = 0.f;
	SetActorHiddenInGame(false);

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->SetFear(FMath::Max(HS->GetFear(), 0.55f));
		// Говорим подсистеме, ОТКУДА шептать: звук должен идти из
		// точки фигуры, а не висеть в наушниках.
		HS->WhisperFrom = GetActorLocation();
		HS->PlayWhisper(0.9f);
	}
}

void AKvCreature::Vanish()
{
	bManifested = false;
	bLeaning = false;
	ManifestAlpha = 0.f;
	if (FigureRoot) FigureRoot->SetRelativeScale3D(FVector::OneVector);
	SetActorHiddenInGame(true);
}

void AKvCreature::StepTowards(const FVector& TargetLocation)
{
	if (!bManifested) return;

	const FVector Dir = (TargetLocation - GetActorLocation()).GetSafeNormal2D();
	if (Dir.IsNearlyZero()) return;

	// ровно один шаг: фигура не бежит — она сокращает расстояние, пока ты смотришь
	AddActorWorldOffset(Dir * 26.f, true);   // 26 см — один шаг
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

	// --- материализация ---
	// Фигура «прорастает» из пола: масштаб по Z идёт от 0.12 к 1.0
	// быстрее, чем поперечные оси, поэтому сначала появляется вытянутая
	// тень, и только потом она обретает плечи. Это классический приём
	// и он честно пугает, потому что силуэт «неправильный» дольше,
	// чем длится сам испуг.
	if (ManifestAlpha < 1.f)
	{
		ManifestAlpha = FMath::Min(1.f, ManifestAlpha + Dt / FMath::Max(0.05f, ManifestDuration));
		const float T = ManifestAlpha;
		// Z обгоняет XY: 0.12→1 при T^0.55, поперечные — при T^1.4
		const float Sz = FMath::Lerp(0.12f, 1.f, FMath::Pow(T, 0.55f));
		const float Sxy = FMath::Lerp(0.55f, 1.f, FMath::Pow(T, 1.4f));
		if (FigureRoot)
		{
			FigureRoot->SetRelativeScale3D(FVector(Sxy, Sxy, Sz));
		}
	}
	else if (FigureRoot && !FigureRoot->GetRelativeScale3D().Equals(FVector::OneVector))
	{
		// Точно в единицу — чтобы не осталось накопленной погрешности.
		FigureRoot->SetRelativeScale3D(FVector::OneVector);
	}

	// Еле заметное покачивание: yaw и roll по 1°, не больше. Человек так не стоит,
	// но и «качающийся манекен» здесь не нужен.
	const float Sway = FMath::Sin(Phase) * IdleSwayAmplitude;
	const float Roll = FMath::Sin(Phase * 0.7f) * IdleSwayAmplitude * 0.35f;
	SetActorRotation(FRotator(BaseRotation.Pitch, BaseRotation.Yaw + Sway, BaseRotation.Roll + Roll));

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		if (Story->IsPeepholeOpen() && !bLeaning && PresenceTime > 6.0f)
		{
			// Фигура делает один шаг К ГЛАЗКУ, а не «вперёд по себе»: иначе она
			// уходит вбок от двери и перестаёт читаться.
			bLeaning = true;
			const FVector DoorPoint(90.f, 1350.f, GetActorLocation().Z);
			StepTowards(DoorPoint);
		}
	}
}
