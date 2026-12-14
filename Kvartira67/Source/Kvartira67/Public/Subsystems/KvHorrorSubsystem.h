#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "KvHorrorSubsystem.generated.h"

class USoundBase;
class USoundWaveProcedural;
class USoundWave;
class USoundMix;
class USoundAttenuation;
class UAudioComponent;
class UCameraShakeBase;

/**
 * Звук и «физиология страха»: сердцебиение, дыхание, шум шагов,
 * скрипы дверей и стуки. Всё — через USoundBase, который Blueprint
 * подставляет из Content/Audio (MetaSounds / зацикленные WAV).
 *
 * В веб-срезе это был синтез на WebAudio; здесь — честные ассеты.
 */
UCLASS()
class KVARTIRA67_API UKvHorrorSubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	UFUNCTION(BlueprintCallable) void RegisterFootstep(float Strength);
	UFUNCTION(BlueprintCallable) void ModifyHeartRate(float Delta);
	UFUNCTION(BlueprintCallable) void SetFear(float NewFear);
	UFUNCTION(BlueprintCallable) float GetFear() const { return Fear; }

	UFUNCTION(BlueprintCallable) void PlayKnock(const FVector& At, int32 Count = 3, float Force = 1.f);
	UFUNCTION(BlueprintCallable) void PlayDoorSwing(const FVector& At, bool bSlam);
	UFUNCTION(BlueprintCallable) void PlayDoorRattle(const FVector& At);
	UFUNCTION(BlueprintCallable) void PlayDoorCreakTick(const FVector& At, float DeltaSeconds);
	UFUNCTION(BlueprintCallable) void PlayStinger();
	UFUNCTION(BlueprintCallable) void PlayWhisper(float Intensity = 0.8f);

	/**
	 * Откуда звучит следующий шёпот. Вызывающий (фигура) ставит свою
	 * точку перед вызовом — звук должен идти из комнаты, а не висеть
	 * в наушниках. Публичное поле, а не параметр: PlayWhisper объявлена
	 * как BlueprintCallable и менять её сигнатуру ради этого не стоит.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio")
	FVector WhisperFrom = FVector::ZeroVector;
	UFUNCTION(BlueprintCallable) void PlayClockTick();
	UFUNCTION(BlueprintCallable) void PlayBreath();
	UFUNCTION(BlueprintCallable) void PlayChildHum();
	UFUNCTION(BlueprintCallable) void PlayPeepholeOn();

	/**
	 * Свет гаснет: щелчок выключателя + «вздох дома».
	 * Раньше самый громкий по смыслу момент игры проходил в тишине.
	 */
	UFUNCTION(BlueprintCallable) void PlayLightsOut(const FVector& At);

	/** Один щелчок выключателя, без «вздоха дома» (свет уже не вернётся). */
	UFUNCTION(BlueprintCallable) void PlaySwitchClick(const FVector& At);

	/** Шелест бумаги: записка на зеркале. */
	UFUNCTION(BlueprintCallable) void PlayPaperRustle(const FVector& At);

	/** Тихий шорох раскрываемого журнала. 2D: это интерфейс, не мир. */
	UFUNCTION(BlueprintCallable) void PlayJournalOpen();

	/** Герой оседает на пол: глухой удар и шорох одежды. */
	UFUNCTION(BlueprintCallable) void PlayBodyFall(const FVector& At);

	/** Низкий уходящий тон под карточкой концовки. 2D. */
	UFUNCTION(BlueprintCallable) void PlayEndingTone();

	/** Тихий выдох под титром главы. 2D. */
	UFUNCTION(BlueprintCallable) void PlayChapterBreathe();

	UFUNCTION(BlueprintCallable) void ToggleMute();

	/**
	 * Процедурные звуки: проект обязан звучать БЕЗ единого ассета.
	 * Пустой USoundBase в свойствах означал полную тишину — ни стука, ни
	 * шагов, и даже страх не рос. Теперь каждый кью генерируется кодом.
	 * Kind: 0 — стук, 1 — скрип, 2 — шаг, 3 — стингер, 4 — тиканье,
	 *       5 — шёпот, 6 — гул ребёнка, 7 — дыхание,
	 *       8 — луп сердцебиения, 9 — луп дыхания.
	 */
	USoundBase* MakeProceduralSound(int32 Kind);

	/** Ленивые геттеры: если Blueprint не подставил ассет, берём процедурный. */
	USoundBase* GetKnockSound();
	USoundBase* GetFootstepSound();
	USoundBase* GetStingerSound();
	USoundBase* GetClockSound();
	USoundBase* GetCreakSound();

	UFUNCTION(BlueprintCallable) bool IsMuted() const { return bMuted; }

	/**
	 * Бюджет шага в секундах «единичной скорости»: расходуется от Norm*dt,
	 * сбрасывается на это значение, когда шаг прозвучал.
	 * ЕДИНЫЙ ИСТОЧНИК ПРАВДЫ: из него считается и звук шага, и длина
	 * шага для покачивания головы. Пока формула жила в двух местах,
	 * они разъезжались: на страхе 0.85 шаг звучал каждые 43 см, а голова
	 * качалась с циклом 72 см — снова «глаз и ухо врут друг другу».
	 */
	float GetStepBudget(float InFear) const
	{
		return FMath::Lerp(0.45f, 0.27f, FMath::Clamp(InFear, 0.f, 1.f));
	}

	/**
	 * Единая точка проигрывания. Раньше M глушил ТОЛЬКО сердце и дыхание:
	 * гул дома, шаги, стингер, стук, шёпот — всё продолжало звучать,
	 * то есть кнопка «выключить звук» не выключала звук.
	 * Теперь все вызовы идут через эти два хелпера.
	 */
	UFUNCTION(BlueprintCallable) void PlaySfx2D(USoundBase* Sound, float Volume, float Pitch = 1.f);
	UFUNCTION(BlueprintCallable) void PlaySfxAt(USoundBase* Sound, const FVector& At, float Volume, float Pitch = 1.f);

	UFUNCTION(BlueprintCallable) void UnfreezeBreathing();

	/**
	 * Полный сброс звука и состояния при «Пройти снова». Без него после
	 * концовки продолжает стучать сердцебиение, а HeartRate остаётся
	 * взвинченным — новая игра начинается с паники из прошлой.
	 */
	UFUNCTION(BlueprintCallable) void ResetHorror();

	/** Ассеты подставляет Blueprint-наследник в редакторе. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* HeartbeatLoop = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* BreathLoop = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* FootstepStone = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* FootstepParquet = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* KnockCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* DoorSwingCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* DoorRattleCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* DoorCreakCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* StingerCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* WhisperCue = nullptr;

	/** Сгенерированные звуки: живут в памяти, ассетов не требуют. */
	UPROPERTY(Transient) TMap<int32, TObjectPtr<USoundBase>> ProceduralCache;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* ClockCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* ChildHumCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* PeepholeCue = nullptr;
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") USoundBase* BreathCue = nullptr;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Audio") TSubclassOf<UCameraShakeBase> FearShake;

protected:
	void UpdateMix();

	UPROPERTY() UAudioComponent* HeartComp = nullptr;
	UPROPERTY() UAudioComponent* BreathComp = nullptr;

	/**
	 * Фоновый гул квартиры. До него в игре не было НИ ОДНОГО постоянного
	 * звука: комната молчала, пока не сработает сюжетное событие, и
	 * молчание читалось не как тишина, а как выключенный звук.
	 */
	UPROPERTY() UAudioComponent* AmbientComp = nullptr;

	float Fear = 0.f;
	float HeartRate = 0.22f;
	/** Задержка перед спадом пульса, с. Разгон от бега и дрожи не вечен. */
	float HeartRateHold = 0.f;
	/**
	 * Огибающая сердцебиения 0..1. Нужна, чтобы луп и входил, и УХОДИЛ:
	 * без неё сердце, включившись один раз при испуге, стучало до
	 * перезапуска игры, даже когда страх давно упал.
	 */
	float HeartFade = 0.f;
	float FootstepBudget = 0.f;
	float CreakBudget = 0.f;
	bool bMuted = false;
	// bBreathFrozen убран: он писался в трёх местах и не читался ни в одном.
	// Дыхание создаётся единственным путём — из UnfreezeBreathing, — а до
	// этого BreathComp просто nullptr, то есть «заморожено» и без флага.
	FTimerHandle MixTimer;
	/** Таймер «вздоха дома» после щелчка. Полем, а не локальной: локальный
	 *  FTimerHandle нечем отменить, и на рестарте он прилетит в чужую сессию. */
	FTimerHandle LightsSighTimer;
};
