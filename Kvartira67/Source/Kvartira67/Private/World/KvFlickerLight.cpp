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

	// ПЛАВНОЕ ГАШЕНИЕ (2.2 с) И ВОЗВРАТ (1.0 с).
	// Цель — 1 при Blackout, 0 при RestoreBrightness. Время идёт линейно,
	// а яркость — по кривой 1.8: лампа накаливания умирает не по таймеру.
	if (IsBlackedOut() || bRestoring)
	{
		const float Target = IsBlackedOut() ? 1.f : 0.f;
		const float Rate = IsBlackedOut() ? 1.f / 2.2f : 1.f;
		BlackoutAlpha = FMath::FInterpConstantTo(BlackoutAlpha, Target, DeltaSeconds, Rate);
		if (BlackoutAlpha <= 0.f || BlackoutAlpha >= 1.f) bRestoring = false;
	}

	// Мертвеющая лампа ещё и вздрагивает: нить гуляет в подобии
	// конвульсии. Это та самая разница между «выключатель щёлкнул»
	// и «дом выключил свет сам».
	//
	// ВАЖНО: Dead = 1 при BlackoutAlpha = 0. Раньше здесь стояло
	// «if (BlackoutAlpha > 0.01) Dead = ...» с Dead по умолчанию 0 —
	// то есть свет оказывался ПОГАШЕН ВЕЗДЕ, где гашение не запускали.
	DropoutPhase += DeltaSeconds * 17.f;
	const float Squiver = 1.f + FMath::Sin(DropoutPhase) * 0.10f * BlackoutAlpha;
	const float Dead = FMath::Pow(1.f - BlackoutAlpha, 1.8f) * Squiver;

	Light->SetIntensity(BaseIntensity * FMath::Max(K, 0.02f) * Dim * Dead);
}

void AKvFlickerLight::Blackout()
{
	// Раньше здесь было BaseIntensity *= 0.04f — свет гас в один кадр.
	// Теперь гасит Tick по BlackoutAlpha за 2.2 с, ровно столько же,
	// сколько звучит «вздох дома». Яркость и FlickerAmount при этом
	// НЕ портим: их можно выставить заново для новой игры.
	if (SavedIntensity > 0.f) return;
	SavedIntensity = BaseIntensity;
	SavedFlicker = FlickerAmount;
	bRestoring = false;
}

void AKvFlickerLight::RestoreBrightness()
{
	if (SavedIntensity <= 0.f) return;
	// Возврат идёт через BlackoutAlpha, а не мгновенно: иначе «Свет снова
	// включён» щёлкал бы из темноты в полную яркость за кадр.
	bRestoring = true;
	BaseIntensity = SavedIntensity;
	FlickerAmount = SavedFlicker;
	SavedIntensity = 0.f;
}
