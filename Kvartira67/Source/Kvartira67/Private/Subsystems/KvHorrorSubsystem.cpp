#include "Subsystems/KvHorrorSubsystem.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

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
	if (!KnockCue || !GetWorld()) return;

	// три удара с паузами — ритм из веб-среза
	const float Gap = 0.34f;
	for (int32 i = 0; i < Count; ++i)
	{
		FTimerHandle H;
		const float Delay = i * Gap;
		const float Volume = FMath::Clamp(0.55f + i * 0.1f, 0.f, 1.f) * Force;
		GetWorld()->GetTimerManager().SetTimer(H, [this, At, Volume]()
		{
			UGameplayStatics::PlaySoundAtLocation(GetWorld(), KnockCue, At, Volume, FMath::FRandRange(0.97f, 1.03f));
			SetFear(FMath::Min(1.f, Fear + 0.12f));
		}, Delay, false);
	}
}

void UKvHorrorSubsystem::PlayDoorSwing(const FVector& At, bool bSlam)
{
	if (!DoorSwingCue || !GetWorld()) return;
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), DoorSwingCue, At, bSlam ? 0.8f : 0.45f, FMath::FRandRange(0.92f, 1.05f));
}

void UKvHorrorSubsystem::PlayDoorRattle(const FVector& At)
{
	if (!DoorRattleCue || !GetWorld()) return;
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), DoorRattleCue, At, 0.55f, FMath::FRandRange(0.95f, 1.05f));
	SetFear(FMath::Min(1.f, Fear + 0.06f));
}

void UKvHorrorSubsystem::PlayDoorCreakTick(const FVector& At, float DeltaSeconds)
{
	CreakBudget += DeltaSeconds;
	if (CreakBudget < 0.28f) return;
	CreakBudget = 0.f;

	if (!DoorCreakCue || !GetWorld()) return;
	UGameplayStatics::PlaySoundAtLocation(GetWorld(), DoorCreakCue, At, 0.18f, FMath::FRandRange(0.9f, 1.1f));
}

void UKvHorrorSubsystem::PlayStinger()
{
	if (!StingerCue || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), StingerCue, 0.9f, FMath::FRandRange(0.96f, 1.04f));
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
	if (!ClockCue || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), ClockCue, 0.30f, FMath::FRandRange(0.99f, 1.01f));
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
