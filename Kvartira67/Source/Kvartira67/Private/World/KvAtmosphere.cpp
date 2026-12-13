#include "World/KvAtmosphere.h"
#include "Kvartira67.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Components/SkyLightComponent.h"
#include "Engine/Scene.h"

AKvAtmosphere::AKvAtmosphere()
{
	PrimaryActorTick.bCanEverTick = true;

	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	SetRootComponent(Fog);
	Fog->SetFogDensity(0.015f);
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetFogInscatteringColor(FLinearColor(0.055f, 0.05f, 0.042f));
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogExtinctionScale(1.4f);
	Fog->SetVolumetricFogScatteringDistribution(0.55f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Fog);
	PostProcess->bUnbound = true;

	// лунный свет: холодный, слабый, чтобы окна светились, но не заливали комнаты
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Fog);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-28.f, 195.f, 0.f));
	Moon->SetIntensity(0.12f);
	Moon->SetLightColor(FLinearColor(0.55f, 0.66f, 0.82f));
	Moon->SetCastShadows(false);
	Moon->bUseTemperature = false;

	Sky = CreateDefaultSubobject<USkyLightComponent>(TEXT("Sky"));
	Sky->SetupAttachment(Fog);
	Sky->SetMobility(EComponentMobility::Movable);
	Sky->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
	Sky->bLowerHemisphereIsBlack = true;
}

void AKvAtmosphere::BeginPlay()
{
	Super::BeginPlay();

	// Пост-процесс из кода: без LUT и ассетов, но с характером.
	FPostProcessSettings& S = PostProcess->Settings;
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Manual;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = 10.6f;

	S.bOverride_BloomIntensity = true;
	S.BloomIntensity = 0.55f;
	S.bOverride_BloomThreshold = true;
	S.BloomThreshold = 0.85f;

	S.bOverride_VignetteIntensity = true;
	S.VignetteIntensity = 0.55f;
	S.bOverride_FilmGrainIntensity = true;
	S.FilmGrainIntensity = 0.16f;

	S.bOverride_SceneFringeIntensity = true;
	S.SceneFringeIntensity = 1.6f;

	S.bOverride_ColorSaturation = true;
	S.ColorSaturation = FVector4(0.90f, 0.90f, 0.90f, 1.f);
	S.bOverride_WhiteTemp = true;
	S.WhiteTemp = 5800.f;

	// глаза привыкли к темноте: базовая экспозиция низкая
	S.bOverride_ColorGain = true;
	S.ColorGain = FVector4(1.05f, 1.0f, 0.93f, 1.f);
}

void AKvAtmosphere::SetDread(float Amount)
{
	TargetDread = FMath::Clamp(Amount, 0.f, 1.f);
}

void AKvAtmosphere::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Dread = FMath::FInterpTo(Dread, TargetDread, DeltaSeconds, 0.6f);

	Fog->SetFogDensity(FMath::Lerp(BaseFogDensity, DreadFogDensity, Dread));
	Fog->SetFogInscatteringColor(FMath::Lerp(FLinearColor(0.055f, 0.05f, 0.042f), FLinearColor(0.03f, 0.028f, 0.026f), Dread));

	// лампа на площадке садится к полуночи; лунный свет, наоборот, становится резче
	if (PostProcess)
	{
		FPostProcessSettings& S = PostProcess->Settings;
		S.VignetteIntensity = FMath::Lerp(0.5f, 0.78f, Dread);
		S.FilmGrainIntensity = FMath::Lerp(0.13f, 0.26f, Dread);
	}
	if (Moon)
	{
		Moon->SetIntensity(FMath::Lerp(0.12f, 0.22f, Dread));
	}
}
