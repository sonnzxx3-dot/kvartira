#include "World/KvFlickerLight.h"
#include "Components/PointLightComponent.h"
#include "Subsystems/KvHorrorSubsystem.h"

AKvFlickerLight::AKvFlickerLight()
{
	PrimaryActorTick.bCanEverTick = true;

	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	SetRootComponent(Light);
	Light->SetMobility(EComponentMobility::Movable);
	Light->SetIntensity(BaseIntensity);
	Light->SetAttenuationRadius(650.f);
	Light->SetCastShadows(true);
	// Мягкие тени: источник конечного размера даёт полутень вместо ножа.
	Light->SetSourceRadius(5.0f);
	Light->SetSoftSourceRadius(10.0f);
	Light->bUseTemperature = true;
	Light->Temperature = 2700.f;
}

void AKvFlickerLight::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Phase += DeltaSeconds * FlickerSpeed;

	// два наложенных синуса дают неровное, «живое» мерцание вместо ровного пульса
	const float Wave = 0.5f + 0.5f * FMath::Sin(Phase) * FMath::Sin(Phase * 0.37f + 1.7f);
	// СВЕТ БОИТСЯ ВМЕСТЕ С ИГРОКОМ.
	// Раньше мерцание было одинаковым всегда: и в тихой спальне на 4%,
	// и в финале на 95%. Но лампа, которая дрожит сильнее, пока герой
	// в панике, — самый дешёвый способ связать картинку с состоянием
	// без единого нового ассета. Мир реагирует, а не просто темнеет.
	float Fear = 0.f;
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		Fear = FMath::Clamp(HS->GetFear(), 0.f, 1.f);
	}

	// 0.25 -> 0.80 амплитуды: при полном страхе лампа почти гаснет в низшей точке
	const float Ampl = FMath::Lerp(FlickerAmount, FMath::Min(0.80f, FlickerAmount + 0.55f), Fear);
	float K = 1.f - Ampl * Wave;

	if (bHasDropouts)
	{
		DropoutTimer -= DeltaSeconds;
		if (DropoutTimer <= 0.f && DropoutLeft <= 0.f)
		{
			DropoutTimer = FMath::FRandRange(2.5f, 9.f);
			DropoutLeft = FMath::FRandRange(0.04f, 0.22f);
		}
		if (DropoutLeft > 0.f)
		{
			DropoutLeft -= DeltaSeconds;
			K *= 0.08f;
		}
	}

	// и общая просадка яркости: паника съедает свет, а не только красит картинку
	const float Dim = FMath::Lerp(1.f, 0.82f, Fear);

	Light->SetIntensity(BaseIntensity * FMath::Max(K, 0.02f) * Dim);
}

void AKvFlickerLight::Blackout()
{
	if (SavedIntensity > 0.f) return;
	SavedIntensity = BaseIntensity;
	SavedFlicker = FlickerAmount;
	BaseIntensity *= 0.04f;
	FlickerAmount = 0.9f;
}

void AKvFlickerLight::RestoreBrightness()
{
	if (SavedIntensity <= 0.f) return;
	BaseIntensity = SavedIntensity;
	FlickerAmount = SavedFlicker;
	SavedIntensity = 0.f;
}
