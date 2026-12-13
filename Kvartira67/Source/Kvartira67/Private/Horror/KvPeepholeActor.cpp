#include "Horror/KvPeepholeActor.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Horror/KvCreature.h"

#include "Camera/CameraComponent.h"
#include "Components/SceneComponent.h"

AKvPeepholeActor::AKvPeepholeActor()
{
	PrimaryActorTick.bCanEverTick = true;

	EyeAnchor = CreateDefaultSubobject<USceneComponent>(TEXT("EyeAnchor"));
	EyeAnchor->SetupAttachment(Root);
	EyeAnchor->SetRelativeLocation(FVector(0.f, 0.f, 0.f));

	PromptText = FText::FromString(TEXT("Посмотреть в глазок"));
	StoryTag = TEXT("peephole");
}

void AKvPeepholeActor::BeginPlay()
{
	Super::BeginPlay();

	// Глазок смотрит наружу: точка чуть внутри двери, взгляд — на площадку.
	// Ориентацию задаём здесь, а не поворотом актора: дверь может стоять как угодно.
	if (EyeAnchor)
	{
		EyeAnchor->SetWorldLocation(GetActorLocation() + GetActorForwardVector() * 3.f);
		EyeAnchor->SetWorldRotation(FRotator(0.f, EyeYaw, 0.f));
	}
}

FVector AKvPeepholeActor::GetInteractLocation_Implementation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, 10.f);
}

FText AKvPeepholeActor::GetPromptText_Implementation() const
{
	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		if (Story->IsPeepholeOpen()) return FText::FromString(TEXT("Отойти от глазка"));
	}
	return PromptText;
}

void AKvPeepholeActor::Interact_Implementation(AKvCharacter* Who)
{
	if (!Who) return;

	if (bLooking) PullBack();
	else LookIn(Who);
}

void AKvPeepholeActor::LookIn(AKvCharacter* Who)
{
	if (!Who || !Who->GetCamera()) return;


	const FRotator EyeRot = EyeAnchor ? EyeAnchor->GetComponentRotation() : FRotator(0.f, EyeYaw, 0.f);
	Who->EnterPeepholeView(EyeAnchor ? EyeAnchor->GetComponentLocation() : GetActorLocation(), EyeRot, PeepholeFov);

	bLooking = true;
	bViewActive = true;
	LookTime = 0.f;

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Story->OpenPeephole();
	}
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayPeepholeOn();
	}
}

void AKvPeepholeActor::PullBack()
{
	bLooking = false;
	bViewActive = false;
	ViewAlpha = 0.f;

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (AKvCharacter* Chr = Cast<AKvCharacter>(PC->GetPawn()))
		{
			Chr->ExitPeepholeView();
			// Закрытие тоже должно щёлкнуть: раньше глазок звучал только на
			// открытии, и возврат камеры проходил в полной тишине.
			if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->PlayPeepholeOn();
			}
			if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
			{
				Story->ClosePeephole();
			}
		}
	}
}

void AKvPeepholeActor::ForceClose()
{
	bLooking = false;
	bViewActive = false;
	ViewAlpha = 0.f;

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Story->ClosePeephole();
	}

	// Никакого PlayPeepholeOn: на рестарте герой уже не у двери,
	// щелчок замка прозвучал бы из пустого коридора.
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (AKvCharacter* Chr = Cast<AKvCharacter>(PC->GetPawn()))
		{
			Chr->AbortPeepholeView();
		}
	}
}

void AKvPeepholeActor::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bLooking) return;
	LookTime += DeltaSeconds;
	ViewAlpha = FMath::Min(1.f, ViewAlpha + DeltaSeconds * 3.2f);

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (AKvCharacter* Chr = Cast<AKvCharacter>(PC->GetPawn()); Chr && Chr->GetCamera())
		{
			// Пока идёт плавный подъезд камеры, FOV ведёт перелёт.
			// Если писать сюда каждый кадр, значения будут драться:
			// перелёт ставит 91.2, дыхание тут же — 92.0, и на границе
			// круга видно мелкое дрожание. Начинаем дышать только
			// после того, как камера встала.
			if (Chr->IsPeepholeBlending()) return;

			// Дыхание «оптики» — это FOV, а не поворот. Поворот камеры здесь
			// категорически нельзя трогать: контроллер перезаписывает его из
			// control rotation, и картинка дёргается.
			const float Sw = FMath::Sin(LookTime * 0.55f) * SwayAmplitude;
			Chr->GetCamera()->FieldOfView = GetPeepholeFov() + Sw * 0.9f;
		}
	}
}

float AKvPeepholeActor::GetPeepholeFov() const
{
	return PeepholeFov;
}
