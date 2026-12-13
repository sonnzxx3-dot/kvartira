#include "World/KvFlickerLight.h"
#include "Components/PointLightComponent.h"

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
	float K = 1.f - FlickerAmount * Wave;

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

	Light->SetIntensity(BaseIntensity * FMath::Max(K, 0.02f));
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
