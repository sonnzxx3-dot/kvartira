#include "World/KvAtmosphere.h"
#include "Kvartira67.h"

#include "Components/ExponentialHeightFogComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/DirectionalLightComponent.h"
#include "Engine/Scene.h"

AKvAtmosphere::AKvAtmosphere()
{
	PrimaryActorTick.bCanEverTick = true;

	// --- туман: работает как «воздух», а не как молоко. Начинается прозрачным и
	//     густеет к полуночи; в объёмном режиме даёт видимые конусы от ламп.
	Fog = CreateDefaultSubobject<UExponentialHeightFogComponent>(TEXT("Fog"));
	SetRootComponent(Fog);
	Fog->SetMobility(EComponentMobility::Movable);
	Fog->SetFogDensity(BaseFogDensity);
	Fog->SetFogHeightFalloff(0.12f);
	Fog->SetFogInscatteringColor(FLinearColor(0.055f, 0.05f, 0.042f));
	Fog->SetVolumetricFog(true);
	Fog->SetVolumetricFogExtinctionScale(1.4f);
	Fog->SetVolumetricFogScatteringDistribution(0.55f);

	PostProcess = CreateDefaultSubobject<UPostProcessComponent>(TEXT("PostProcess"));
	PostProcess->SetupAttachment(Fog);
	PostProcess->bUnbound = true;

	// --- лунный свет: он должен не «освещать», а очерчивать. Отбрасывает тени,
	//     поэтому окна и дверные проёмы читаются как источники.
	Moon = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Moon"));
	Moon->SetupAttachment(Fog);
	Moon->SetMobility(EComponentMobility::Movable);
	Moon->SetRelativeRotation(FRotator(-32.f, 200.f, 0.f));
	Moon->SetIntensity(0.9f);
	Moon->SetLightColor(FLinearColor(0.52f, 0.64f, 0.86f));
	Moon->SetCastShadows(true);
	Moon->bUseTemperature = false;

	// --- заполняющий свет: без него в комнатах, куда не достаёт лампа, чёрный
	//     провал — и игрок не понимает, где стены. Тени не отбрасывает, поэтому дешёвый.
	Fill = CreateDefaultSubobject<UDirectionalLightComponent>(TEXT("Fill"));
	Fill->SetupAttachment(Fog);
	Fill->SetMobility(EComponentMobility::Movable);
	Fill->SetRelativeRotation(FRotator(-18.f, 20.f, 0.f));
	Fill->SetIntensity(0.35f);
	Fill->SetLightColor(FLinearColor(0.36f, 0.40f, 0.52f));
	Fill->SetCastShadows(false);
	Fill->bUseTemperature = false;
}

void AKvAtmosphere::BeginPlay()
{
	Super::BeginPlay();

	// Пост-процесс из кода: без LUT и ассетов, но с характером.
	FPostProcessSettings& S = PostProcess->Settings;

	// Экспозиция: штатная гистограммная адаптация движка (её диапазон EV100 хорошо
	// проверен на тёмных сценах) плюс небольшой отрицательный bias — квартира должна
	// читаться тёмной, но не проваливаться в чёрное.
	S.bOverride_AutoExposureMethod = true;
	S.AutoExposureMethod = EAutoExposureMethod::AEM_Histogram;
	S.bOverride_AutoExposureSpeedUp = true;
	S.AutoExposureSpeedUp = 1.2f;
	S.bOverride_AutoExposureSpeedDown = true;
	S.AutoExposureSpeedDown = 1.2f;
	S.bOverride_AutoExposureBias = true;
	S.AutoExposureBias = -0.6f;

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
	// Тип поля — FVector4 (по документации API 5.8), не FVector4f.
	// Не «исправлять» на FVector4f: это даст несовпадение типов.
	S.ColorSaturation = FVector4(0.90f, 0.90f, 0.90f, 1.f);
	S.bOverride_WhiteTemp = true;
	S.WhiteTemp = 5800.f;

	// тёплый сдвиг: старый паркет, обои, лампы накаливания
	S.bOverride_ColorGain = true;
	S.ColorGain = FVector4(1.05f, 1.0f, 0.93f, 1.f);

	// --- ЗАТЕНЕНИЕ ВБЛИЗИ ---
	// Без AO стена и примыкающая к ней тумбочка выглядят как одна плоскость:
	// в тёмной комнате нет ни одного тёмного стыка, и глаз читает сцену
	// плоской. Это главная причина ощущения «топорно», и она не в текстурах,
	// а в отсутствии контактных теней.
	// Метод SSAO, а не лучевой: лучевой требует Lumen и заметно дороже,
	// а квартира — маленькое замкнутое пространство, где SSAO хватает.
	S.bOverride_AmbientOcclusionIntensity = true;
	S.AmbientOcclusionIntensity = 0.85f;
	S.bOverride_AmbientOcclusionRadius = true;
	S.AmbientOcclusionRadius = 42.f;
	S.bOverride_AmbientOcclusionPower = true;
	S.AmbientOcclusionPower = 2.1f;
	S.bOverride_AmbientOcclusionBias = true;
	S.AmbientOcclusionBias = 6.f;

	// --- КОНТРАСТ И ГЛУБИНА ---
	// Лёгкий подъём контраста в тенях: без него тёмные углы сливаются
	// в одно серое пятно, и там нечего рассматривать.
	S.bOverride_ColorContrast = true;
	S.ColorContrast = FVector4(1.06f, 1.06f, 1.05f, 1.f);

	// Тёмные тона чуть синее, светлые — теплее: комнатный свет накаливания
	// против синевы за окном. Разделение по яркости даёт «киношную» картинку
	// без цветокоррекции ассетом.
	S.bOverride_ColorGamma = true;
	S.ColorGamma = FVector4(0.98f, 0.99f, 1.03f, 1.f);

	// Блики гасим: голый DefaultMaterial блестит как пластик, а обои и
	// дерево не должны. Это заметно на лампах и на зеркале.
	S.bOverride_SpecularScale = true;
	S.SpecularScale = 0.55f;

	// Глубина резкости. Совсем мягкая, но она отделяет ближний план от
	// дальнего, и коридор перестаёт быть плоской картинкой.
	S.bOverride_DepthOfFieldFocalDistance = true;
	S.DepthOfFieldFocalDistance = 260.f;
	S.bOverride_DepthOfFieldFstop = true;
	S.DepthOfFieldFstop = 2.8f;
	S.bOverride_DepthOfFieldSensorWidth = true;
	S.DepthOfFieldSensorWidth = 36.f;

	// туман подтягиваем к стартовым значениям (конструктор мог выполниться до
	// применения UPROPERTY из Blueprint-наследника)
	Fog->SetFogDensity(BaseFogDensity);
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

	// ближе к полуночи воздух гуще, виньетка и зерно злее, луна резче
	if (PostProcess)
	{
		FPostProcessSettings& S = PostProcess->Settings;
		S.VignetteIntensity = FMath::Lerp(0.50f, 0.78f, Dread);
		S.FilmGrainIntensity = FMath::Lerp(0.13f, 0.26f, Dread);

		// ХРОМАТИЧЕСКАЯ АБЕРРАЦИЯ от страха. Базовые 1.6 стоят в настройках
		// насовсем; здесь она растёт до 3.4 при полной панике. Это самая
		// читаемая примета «мне плохо» в кадре — края расходятся на цвета
		// ровно в тот момент, когда страх подскакивает.
		S.SceneFringeIntensity = FMath::Lerp(1.6f, 3.4f, Dread);

		// Насыщенность падает: кровь отливает от лица, мир сереет.
		// Без этого приём «страшно» держится только на звуке.
		const float Desat = FMath::Lerp(0.90f, 0.62f, Dread);
		S.ColorSaturation = FVector4(Desat, Desat, Desat * 1.02f, 1.f);

		// Тени густеют: экспозиция уходит вниз, комната будто сжимается.
		S.AutoExposureBias = FMath::Lerp(-0.6f, -1.15f, Dread);
	}
	if (Moon)
	{
		Moon->SetIntensity(FMath::Lerp(0.9f, 1.6f, Dread));
	}
	if (Fill)
	{
		// заполняющий свет садится вместе со страхом: мир буквально темнеет
		Fill->SetIntensity(FMath::Lerp(0.35f, 0.14f, Dread));
	}
}
