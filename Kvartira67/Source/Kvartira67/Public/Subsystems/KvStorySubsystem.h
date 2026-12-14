#pragma once

#include "CoreMinimal.h"
#include "Subsystems/WorldSubsystem.h"
#include "Core/KvTypes.h"
#include "KvStorySubsystem.generated.h"

class AKvCharacter;
class AKvCreature;
class AKvAtmosphere;
class AKvHud;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKvSubtitle, const FText&, Text);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKvChapterChanged, EKvChapter, Chapter, int32, ClockMinutes);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FKvEndingReached, EKvEnding, Ending);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FKvTaskChanged, FName, Id, bool, bDone);

/**
 * Сердце сюжета: главы, часы (которые стоят на 23:67), стук, глазок, записка,
 * ритуал у зеркала и выбор концовки. Все таймеры — через WorldTimerManager,
 * чтобы пауза и реальное время не расходились.
 *
 * Веб-срез — прототип; здесь та же последовательность, но в терминах UE.
 */
UCLASS()
class KVARTIRA67_API UKvStorySubsystem : public UWorldSubsystem
{
	GENERATED_BODY()

public:
	// USubsystem
	virtual void Initialize(FSubsystemCollectionBase& Collection) override;
	virtual void Deinitialize() override;

	/** Вызывается персонажем каждый кадр. Здесь — триггеры зон и ритуал. */
	void TickStory(float DeltaSeconds, const FVector& PlayerLocation, const FVector& EyeLocation, const FVector& EyeForward);

	/** Единая точка входа для AKvInteractableActor. */
	UFUNCTION(BlueprintCallable) void HandleInteraction(FName StoryTag, AKvCharacter* Who);

	/** Запуск сценария — из BeginPlay геймода/игрока. */
	UFUNCTION(BlueprintCallable) void StartStory();
	UFUNCTION(BlueprintCallable) void ResetStory();

	UFUNCTION(BlueprintCallable) void ToggleJournal();
	UFUNCTION(BlueprintCallable) bool IsJournalOpen() const { return bJournalOpen; }
	UFUNCTION(BlueprintCallable) void SetJournalOpen(bool bOpen);

	/** HUD находит игрока через сабсистему. */
	UFUNCTION(BlueprintPure) AKvCharacter* GetPlayerCharacter() const;

	/** Показывать ли подсказку «Встать с кровати» / финальные титры. */
	UFUNCTION(BlueprintCallable) void ShowHudPrompt(const FText& Text);
	UFUNCTION(BlueprintCallable) void ClearHudPrompt();

	/**
	 * Свет в щели под входной дверью: 0 — темно, 1 — по ту сторону стоит
	 * кто-то с лампой. Раньше функция была пустой заглушкой с (void)Alpha,
	 * то есть весь эффект «кто-то пришёл» не существовал.
	 */
	UFUNCTION(BlueprintCallable) void SetDoorGapGlow(float Alpha);

	UFUNCTION(BlueprintCallable) void AddTask(FName Id, const FText& Text);
	UFUNCTION(BlueprintCallable) void CompleteTask(FName Id);
	const TArray<FKvTask>& GetTasks() const { return Tasks; }
	UFUNCTION(BlueprintPure) bool HasTask(FName Id) const;

	/** Часы: минуты от полуночи (0..~1500). 23:47 = 1427. */
	UFUNCTION(BlueprintCallable) void SetClock(int32 Minutes, bool bJitter = false);
	UFUNCTION(BlueprintCallable) int32 GetClockMinutes() const { return ClockMinutes; }

	/**
	 * Насколько зеркало «не в порядке», 0..1.
	 * Растёт от страха и от того, прочитана ли записка; до ритуала
	 * держится низко, чтобы в спокойной спальне зеркало было просто
	 * зеркалом.
	 */
	UFUNCTION(BlueprintCallable) float GetMirrorDread() const { return MirrorDread; }
	UFUNCTION(BlueprintCallable) FText GetClockText() const;

	UFUNCTION(BlueprintCallable) void ShowSubtitle(const FText& Text, float Duration = 4.6f, bool bItalic = false);
	UFUNCTION(BlueprintCallable) void ShowToast(const FText& Text);

	UFUNCTION(BlueprintCallable) void SetCurrentChapter(EKvChapter NewChapter);
	EKvChapter GetChapter() const { return Chapter; }

	/** Записка на зеркале — называется ритуалом. */
	UFUNCTION(BlueprintCallable) void OnRitualNoteRead();
	UFUNCTION(BlueprintCallable) void DoLightsOff();
	UFUNCTION(BlueprintCallable) void DoLightsOn();

	UFUNCTION(BlueprintCallable) void TriggerKnockSequence();
	UFUNCTION(BlueprintCallable) void OpenPeephole();
	UFUNCTION(BlueprintCallable) void ClosePeephole();
	UFUNCTION(BlueprintCallable) bool IsPeepholeOpen() const { return bPeepholeOpen; }

	UFUNCTION(BlueprintCallable) void TriggerRitual();
	UFUNCTION(BlueprintCallable) void ChooseEndingAndFinish();
	EKvEnding GetEnding() const { return Ending; }

	UPROPERTY(BlueprintAssignable) FKvSubtitle OnSubtitle;
	UPROPERTY(BlueprintAssignable) FKvChapterChanged OnChapterChanged;
	UPROPERTY(BlueprintAssignable) FKvEndingReached OnEndingReached;
	UPROPERTY(BlueprintAssignable) FKvTaskChanged OnTaskChanged;

	// --- флаги, которые читает Blueprint-логика квартиры ---
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bWokeUp = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bSawClock = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bKnocked = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bLookedThroughPeephole = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bNoteRead = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bLightsOff = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bBedroomDoorClosed = false;
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") bool bRitualDone = false;

	/** Ссылка на монстра в квартире — ставится его собственным BeginPlay. */
	UPROPERTY() TWeakObjectPtr<AKvCreature> Creature;

	UPROPERTY() TWeakObjectPtr<AKvAtmosphere> Atmosphere;

	/** Листок записки, который появляется на зеркале после глазка. */
	UPROPERTY() TWeakObjectPtr<AActor> NoteActor;
	/**
	 * Зеркало в спальне. До ритуала это просто тёмный прямоугольник на
	 * стене: игрок смотрит в него и ничего не чувствует. Теперь оно
	 * реагирует на происходящее — темнеет и дрожит по мере приближения
	 * развязки, а в кульминации вспыхивает холодным светом.
	 */
	UPROPERTY() TWeakObjectPtr<AActor> MirrorActor;

	/** Ссылка на HUD/игрока, чтобы не искать каждый кадр. */
	UPROPERTY() TWeakObjectPtr<AKvCharacter> PlayerCharacter;

	/** Текущая подсказка HUD (E). */
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") FText HudPrompt;

	/** Игровая сцена: сюда пост-процесс и свет реагируют на страх. */
	UPROPERTY(BlueprintReadOnly, Category = "Kvartira|Story") float Fear = 0.f;

	/** Комната, где сейчас стоит игрок: для субтитров входа. */
	UFUNCTION(BlueprintCallable) FName GetRoomAt(const FVector& Location) const;

protected:
	void TickZoneTriggers(float DeltaSeconds, const FVector& PlayerLocation, const FVector& EyeLocation, const FVector& EyeForward);
	void TickRitual(float DeltaSeconds, const FVector& EyeLocation, const FVector& EyeForward);
	void TickClock(float DeltaSeconds);

	void EnterHallBeat();
	void EnterBedroomBeat();
	void EnterKitchenBeat();

	void DoKnock();
	void SpawnNoteOnMirror();

	bool IsLookingAtBedroomMirror(const FVector& EyeLocation, const FVector& EyeForward) const;

	/** Ищет зеркало спальни и ведёт MirrorDread по сюжету. */
	void TickMirror(float DeltaSeconds);

	/** Перекрашивает зеркало по MirrorDread: от стекла к чёрной воде. */
	void UpdateMirrorMaterial();

	FTransform StairwellSpawn() const;

private:
	TArray<FKvTask> Tasks;

	EKvChapter Chapter = EKvChapter::Wake;
	EKvEnding Ending = EKvEnding::None;

	int32 ClockMinutes = 23 * 60 + 47;
	bool bClockJitter = false;
	/** Концовка «Вера»: часы освобождены и больше не режутся по 23:67. */
	bool bClockFreed = false;
	bool bJournalOpen = false;
	bool bStoryStarted = false;
	bool bPeepholeOpen = false;
	bool bPeepholeArrived = false;
	bool bHallFigure = false;
	/// Зеркало в коридоре уже показало фигуру за спиной (жуткий бит — один раз).
	bool bHallMirrorSeen = false;
	/// Зеркало в ванной уже отдало свою реплику.
	bool bBathMirrorSeen = false;

	float HallInTime = -1.f;
	float PeepholeOpenTime = -1.f;
	float RitualGazeTime = 0.f;
	float NoteCooldown = 0.f;

	FTimerHandle KnockTimerA, KnockTimerB, ClockJitterTimer, FinalTimer, WakeTimer;

	// Отложенные реплики. Раньше это были ЛОКАЛЬНЫЕ переменные внутри лямбд:
	// их никто не мог отменить, и после «Пройти снова» в новую игру прилетали
	// субтитры и спавны из прошлой сессии («В конце коридора кто-то стоял»,
	// «Ещё раз. Дважды», записка на зеркале).
	FTimerHandle HallFigureTimer;    // фигура в конце коридора
	FTimerHandle KnockDelayTimer;    // стук после осмотра часов
	FTimerHandle MirrorLineTimer;    // вторая реплика зеркала
	FTimerHandle NoteSpawnTimer;     // появление записки
	FTimerHandle DoorWarnTimer;      // «дверь в спальню ещё открыта»
	FTimerHandle DoorGapTimer;       // свет в щели под входной дверью гаснет
	FTimerHandle EndingDelayTimer;   // карточка концовки
	FTimerHandle FigureHideTimer;    // фигура в коридоре исчезает

	/** Текущее «неблагополучие» зеркала, сглаженное 0..1. */
	float MirrorDread = 0.f;
	/** Сколько раз дёргали запертую входную дверь. Вклад в страх падает вдвое. */
	int32 EntranceTryCount = 0;
	/** Кэш компонента зеркала: искать его каждый кадр незачем. */
	TWeakObjectPtr<class UMeshComponent> MirrorMesh;
	/** СВОЙ экземпляр материала зеркала спальни (не общий на палитру). */
	TWeakObjectPtr<class UMaterialInstanceDynamic> MirrorMID;

	/** Лампа в щели под входной дверью. Создаётся лениво, при первом
	 *  ненулевом Alpha: до этого в подъезде темно и свет не нужен. */
	UPROPERTY() class UPointLightComponent* DoorGapLight = nullptr;
	UPROPERTY() class AActor* DoorGapActor = nullptr;
	float DoorGapGlow = -1.f;        // -1 = «ещё не выставляли»

	// одноразовые зоны
	bool bHallEntered = false;
	bool bKitchenEntered = false;
	bool bBedroomEntered = false;
	bool bBedroomEnteredFirstTime = false;

	float MirrorLookAccum = 0.f;

	/** Накопитель на тиканье часов: секунда реального времени = один «тик». */
	float ClockTickAccum = 0.f;
	/** Дробный накопитель минут часов: целое копится здесь, иначе не идут. */
	float ClockMinAccum = 0.f;
};
