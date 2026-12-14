#include "World/KvSubtleMotion.h"
#include "Subsystems/KvHorrorSubsystem.h"

AKvSubtleMotion::AKvSubtleMotion()
{
	// Тикать надо каждый кадр — это и есть смысл актора.
	PrimaryActorTick.bCanEverTick = true;
	// Даже в паузе пусть стоит: момент паузы — не повод для дёрганья.
	PrimaryActorTick.bTickEvenWhenPaused = false;

	// Корень нужен, иначе не к чему прикреплять и SetActorRotation не даст
	// ожидаемого: у актора без корня трансформ всё равно есть, но при
	// прикреплении к билдеру квартиры это единственный способ не потерять
	// базу для покачивания.
	USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AKvSubtleMotion::BeginPlay()
{
	Super::BeginPlay();

	// Базу запоминаем ПОСЛЕ того, как билдер выставил трансформ:
	// если снять её в конструкторе, покачивание начнётся от нуля и
	// объект прыгнет на место в первом же кадре.
	BaseRotation = GetActorRotation();
	BaseScale = GetActorScale3D();
	Phase = PhaseOffset;
}

void AKvSubtleMotion::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (!bActive) return;

	Phase += DeltaSeconds * Frequency * 2.f * PI;

	// Два синуса в разных фазах дают НЕПОВТОРЯЮЩЕЕСЯ движение: с одним
	// синусом глаз ловит ритм через пару секунд, и качание начинает
	// читаться как механизм, а не как сквозняк.
	const float Swing = FMath::Sin(Phase) * 0.7f + FMath::Sin(Phase * 2.31f + 0.8f) * 0.3f;
	const float SwingPitch = FMath::Sin(Phase * 0.63f + 2.1f);

	// Комната дышит тем сильнее, чем страшнее: на старте шторы еле
	// живы (множитель 1), к финалу их заметно тянет (1 + SwayFearGain).
	// Без подсистемы (или вне игры) остаётся базовая амплитуда.
	float Gain = 1.f;
	if (UKvHorrorSubsystem* HS = GetWorld() ? GetWorld()->GetSubsystem<UKvHorrorSubsystem>() : nullptr)
	{
		Gain = 1.f + SwayFearGain * FMath::Clamp(HS->GetFear(), 0.f, 1.f);
	}

	FRotator R = BaseRotation;
	R.Roll += Swing * SwayDegrees * Gain;
	R.Pitch += SwingPitch * SwayDegreesPitch * Gain;
	SetActorRotation(R);

	if (PulseScale > 0.f)
	{
		const float P = 1.f + FMath::Sin(Phase * 0.81f + 1.2f) * PulseScale;
		SetActorScale3D(BaseScale * P);
	}
}
