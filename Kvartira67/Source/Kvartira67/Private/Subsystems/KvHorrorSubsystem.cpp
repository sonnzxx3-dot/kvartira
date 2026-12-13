#include "Subsystems/KvHorrorSubsystem.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"


// ============================================================================
//  ПРОЦЕДУРНЫЙ ЗВУК
//  Проект обязан звучать без единого ассета в Content/Audio. Раньше все
//  кью были nullptr, и каждая функция выходила первой строкой:
//    if (!KnockCue) return;
//  То есть в игре стояла полная тишина — ни стука, ни шагов, ни тиканья.
//  Теперь звук синтезируется в PCM-буфер и играется как USoundWave.
// ============================================================================
USoundBase* UKvHorrorSubsystem::MakeProceduralSound(int32 Kind)
{
	if (const TObjectPtr<USoundBase>* Found = ProceduralCache.Find(Kind))
	{
		return Found->Get();
	}

	// Частота дискретизации и длительность зависят от типа звука.
	int32 SampleRate = 44100;
	float Duration = 0.25f;
	switch (Kind)
	{
	case 0: Duration = 0.28f; break;  // стук
	case 1: Duration = 0.55f; break;  // скрип
	case 2: Duration = 0.14f; break;  // шаг
	case 3: Duration = 1.60f; break;  // стингер
	case 4: Duration = 0.09f; break;  // тиканье
	default: break;
	}

	const int32 NumSamples = FMath::Max(1, FMath::RoundToInt(SampleRate * Duration));
	TArray<int16> PCM;
	PCM.SetNumUninitialized(NumSamples);

	FRandomStream Rnd(Kind * 7919 + 13);

	for (int32 i = 0; i < NumSamples; ++i)
	{
		const float T = static_cast<float>(i) / SampleRate;
		const float U = static_cast<float>(i) / NumSamples;   // 0..1 по времени
		float Sample = 0.f;

		switch (Kind)
		{
		case 0: // стук: короткий низкий удар с быстрым затуханием
			{
				const float Env = FMath::Exp(-T * 26.f);
				const float Tone = FMath::Sin(2.f * PI * 92.f * T);
				const float Body = FMath::Sin(2.f * PI * 168.f * T) * 0.45f;
				Sample = (Tone + Body) * Env;
			}
			break;

		case 1: // скрип двери: узкий резонанс с дрожанием частоты
			{
				const float Env = FMath::Sin(PI * U);          // плавный вход/выход
				const float Wobble = FMath::Sin(2.f * PI * 5.5f * T) * 26.f;
				const float Freq = 620.f + Wobble;
				Sample = FMath::Sin(2.f * PI * Freq * T) * 0.5f * Env;
				Sample += FMath::Sin(2.f * PI * Freq * 2.02f * T) * 0.18f * Env;
			}
			break;

		case 2: // шаг: шумовой всплеск, обрезанный по низам
			{
				const float Env = FMath::Exp(-T * 55.f);
				const float Noise = Rnd.FRandRange(-1.f, 1.f);
				const float Thump = FMath::Sin(2.f * PI * 74.f * T);
				Sample = (Noise * 0.55f + Thump * 0.65f) * Env;
			}
			break;

		case 3: // стингер: нарастающий диссонанс, две расстроенные волны
			{
				const float Env = FMath::SmoothStep(0.f, 0.35f, U) * (1.f - FMath::SmoothStep(0.55f, 1.f, U));
				const float F1 = 196.f * (1.f + U * 1.6f);
				const float F2 = 207.f * (1.f + U * 1.6f);   // расстройка = тревога
				Sample = (FMath::Sin(2.f * PI * F1 * T) + FMath::Sin(2.f * PI * F2 * T)) * 0.42f * Env;
				Sample += Rnd.FRandRange(-1.f, 1.f) * 0.10f * Env;
			}
			break;

		case 4: // тиканье: щелчок высокого фильтра
			{
				const float Env = FMath::Exp(-T * 130.f);
				Sample = (FMath::Sin(2.f * PI * 2100.f * T) * 0.6f
						+ Rnd.FRandRange(-1.f, 1.f) * 0.4f) * Env;
			}
			break;
		}

		PCM[i] = static_cast<int16>(FMath::Clamp(Sample, -1.f, 1.f) * 32760.f);
	}

	// USoundWave держит сырой PCM и играется без импорта ассета.
	USoundWave* Wave = NewObject<USoundWave>(this);
	if (!Wave) return nullptr;

	Wave->SetSampleRate(SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Duration;
	Wave->SoundGroup = SOUNDGROUP_Default;
	Wave->bLooping = false;

	// Копируем буфер в RawPCMData: движок сам создаст сэмпл при первом проигрывании.
	Wave->RawPCMDataSize = PCM.Num() * sizeof(int16);
	Wave->RawPCMData = static_cast<uint8*>(FMemory::Malloc(Wave->RawPCMDataSize));
	FMemory::Memcpy(Wave->RawPCMData, PCM.GetData(), Wave->RawPCMDataSize);

	ProceduralCache.Add(Kind, Wave);
	return Wave;
}

USoundBase* UKvHorrorSubsystem::GetKnockSound()
{
	return KnockCue ? KnockCue : MakeProceduralSound(0);
}

USoundBase* UKvHorrorSubsystem::GetFootstepSound()
{
	if (FootstepParquet) return FootstepParquet;
	if (FootstepStone)   return FootstepStone;
	return MakeProceduralSound(2);
}

USoundBase* UKvHorrorSubsystem::GetStingerSound()
{
	return StingerCue ? StingerCue : MakeProceduralSound(3);
}

USoundBase* UKvHorrorSubsystem::GetClockSound()
{
	return ClockCue ? ClockCue : MakeProceduralSound(4);
}

USoundBase* UKvHorrorSubsystem::GetCreakSound()
{
	return DoorCreakCue ? DoorCreakCue : MakeProceduralSound(1);
}

void UKvHorrorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(MixTimer, [this]() { UpdateMix(); }, 0.15f, true);
	}
}

void UKvHorrorSubsystem::Deinitialize()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(MixTimer);
	}
	Super::Deinitialize();
}

void UKvHorrorSubsystem::RegisterFootstep(float Strength)
{
	FootstepBudget -= Strength;
	if (FootstepBudget > 0.f) return;
	FootstepBudget = FMath::Lerp(0.62f, 0.30f, Fear);

	if (!GetWorld()) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;

	USoundBase* Cue = FMath::FRand() < 0.5f ? FootstepParquet : FootstepStone;
	if (!Cue) return;

	// шаги — не громкие: они должны пугать тишиной, а не громкостью
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Cue, PC->GetPawn() ? PC->GetPawn()->GetActorLocation() : FVector::ZeroVector,
		0.12f + Fear * 0.10f, FMath::FRandRange(0.94f, 1.06f));
}

void UKvHorrorSubsystem::ModifyHeartRate(float Delta)
{
	HeartRate = FMath::Clamp(HeartRate + Delta, 0.18f, 1.25f);
}

void UKvHorrorSubsystem::SetFear(float NewFear)
{
	Fear = FMath::Clamp(NewFear, 0.f, 1.f);
}

void UKvHorrorSubsystem::PlayKnock(const FVector& At, int32 Count, float Force)
{
	USoundBase* Cue = GetKnockSound();
	if (!Cue || !GetWorld()) return;

	// три удара с паузами — ритм из веб-среза
	const float Gap = 0.34f;
	for (int32 i = 0; i < Count; ++i)
	{
		FTimerHandle H;
		const float Delay = i * Gap;
		const float Volume = FMath::Clamp(0.55f + i * 0.1f, 0.f, 1.f) * Force;
		GetWorld()->GetTimerManager().SetTimer(H, [this, At, Volume]()
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), Cue, At, Volume, FMath::FRandRange(0.97f, 1.03f));
			SetFear(FMath::Min(1.f, Fear + 0.12f));
		}, Delay, false);
	}
}

void UKvHorrorSubsystem::PlayDoorSwing(const FVector& At, bool bSlam)
{
	USoundBase* Cue = DoorSwingCue ? DoorSwingCue : GetCreakSound();
	if (!Cue || !GetWorld()) return;
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Cue, At, bSlam ? 0.8f : 0.45f, FMath::FRandRange(0.92f, 1.05f));
}

void UKvHorrorSubsystem::PlayDoorRattle(const FVector& At)
{
	USoundBase* Cue = DoorRattleCue ? DoorRattleCue : GetKnockSound();
	if (!Cue || !GetWorld()) return;
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Cue, At, 0.55f, FMath::FRandRange(0.95f, 1.05f));
	SetFear(FMath::Min(1.f, Fear + 0.06f));
}

void UKvHorrorSubsystem::PlayDoorCreakTick(const FVector& At, float DeltaSeconds)
{
	CreakBudget += DeltaSeconds;
	if (CreakBudget < 0.28f) return;
	CreakBudget = 0.f;

	USoundBase* Cue = GetCreakSound();
	if (!Cue || !GetWorld()) return;
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Cue, At, 0.18f, FMath::FRandRange(0.9f, 1.1f));
}

void UKvHorrorSubsystem::PlayStinger()
{
	USoundBase* Stinger = GetStingerSound();
	if (!Stinger || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), Stinger, 0.9f, FMath::FRandRange(0.96f, 1.04f));
	SetFear(1.f);

	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (FearShake) PC->ClientStartCameraShake(FearShake);
	}
}

void UKvHorrorSubsystem::PlayWhisper(float Intensity)
{
	if (!WhisperCue || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), WhisperCue, 0.35f * Intensity, FMath::FRandRange(0.9f, 1.1f));
}

void UKvHorrorSubsystem::PlayClockTick()
{
	USoundBase* Tick = GetClockSound();
	if (!Tick || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), Tick, 0.30f, FMath::FRandRange(0.99f, 1.01f));
}

void UKvHorrorSubsystem::PlayBreath()
{
	if (!GetWorld()) return;
	if (BreathCue) UGameplayStatics::PlaySound2D(GetWorld(), BreathCue, 0.25f);
}

void UKvHorrorSubsystem::PlayChildHum()
{
	if (!ChildHumCue || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), ChildHumCue, 0.30f, 0.98f);
	SetFear(FMath::Min(1.f, Fear + 0.25f));
}

void UKvHorrorSubsystem::PlayPeepholeOn()
{
	if (!PeepholeCue || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), PeepholeCue, 0.5f);
}

void UKvHorrorSubsystem::UnfreezeBreathing()
{
	bBreathFrozen = false;
	if (!BreathLoop || !GetWorld()) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn()) return;
	BreathComp = UGameplayStatics::CreateSound2D(GetWorld(), BreathLoop, 0.18f, 1.f, 0.f, nullptr, false, false);
	if (BreathComp) BreathComp->Play();
}

void UKvHorrorSubsystem::UpdateMix()
{
	if (bMuted) return;

	// Нет ни одного аудиоассета (срез без Content/Audio) — микшер не нужен вовсе.
	if (!HeartbeatLoop && !BreathLoop && !HeartComp && !BreathComp) return;

	// сердцебиение стартует само, как только страх поднимается выше порога
	if (!HeartComp && HeartbeatLoop && Fear > 0.08f && GetWorld())
	{
		HeartComp = UGameplayStatics::CreateSound2D(GetWorld(), HeartbeatLoop, 0.f, 1.f, 0.f, nullptr, false, false);
		if (HeartComp) HeartComp->Play();
	}
	if (HeartComp)
	{
		HeartComp->SetVolumeMultiplier(FMath::Clamp(Fear * 0.55f, 0.f, 0.7f));
		const float Pitch = FMath::Lerp(0.92f, 1.22f, HeartRate);
		HeartComp->SetPitchMultiplier(Pitch);
	}
	if (BreathComp)
	{
		BreathComp->SetVolumeMultiplier(FMath::Clamp(0.10f + Fear * 0.35f, 0.05f, 0.5f));
	}
}

void UKvHorrorSubsystem::ToggleMute()
{
	bMuted = !bMuted;
	if (bMuted)
	{
		if (HeartComp) HeartComp->SetVolumeMultiplier(0.f);
		if (BreathComp) BreathComp->SetVolumeMultiplier(0.f);
	}
}
