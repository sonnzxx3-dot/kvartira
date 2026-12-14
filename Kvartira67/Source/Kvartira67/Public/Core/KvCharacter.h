#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KvCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UCharacterMovementComponent;
class AKvPlayerController;
class AKvCreature;

/**
 * Герой. Первое лицо, медленный шаг, дыхание и наклон корпуса.
 * Скорости подобраны под тесную квартиру: 1.6 м/с шаг, 3.0 м/с «быстро».
 */
UCLASS()
class KVARTIRA67_API AKvCharacter : public ACharacter
{
	GENERATED_BODY()

public:
	AKvCharacter();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupPlayerInputComponent(UInputComponent* PlayerInputComponent) override;

	/** Взгляд в глазок: камера переезжает к двери, управление замораживается. */
	void EnterPeepholeView(const FVector& EyeLocation, const FRotator& EyeRotation, float FovOverride);

	/**
	 * Идёт перелёт камеры к глазку или обратно. Пока он идёт, FOV ведёт
	 * перелёт — актор глазка не должен перезаписывать его своим «дыханием».
	 *
	 * В public: зовётся из AKvPeepholeActor::Tick. Этот класс уже один
	 * раз ловил такую ошибку — WhisperFrom попал в protected и не
	 * собрался бы из AKvCreature.
	 */
	bool IsPeepholeBlending() const { return bPeepBlending; }

	/**
	 * Жёстко прекратить режим глазка: без перелёта, без звука, без
	 * возврата FOV. Только для рестарта: плавный перелёт там всё равно
	 * превращается в двойной рывок, потому что героя телепортирует.
	 *
	 * В public: зовётся из AKvPeepholeActor::ForceClose.
	 */
	UFUNCTION(BlueprintCallable) void AbortPeepholeView();

	/** Идёт финальное падение: герой уже лежит, управление снято. */
	UFUNCTION(BlueprintPure) bool IsInFinalFall() const { return bFinalFall; }
	void ExitPeepholeView();

	/** Кинематографичная «съезжающая» камера для финала. */
	/**
	 * Тряска камеры. Вызывается из испугов (стингер, шаг фигуры, хлопок
	 * двери). Живёт здесь, а не через UCameraShakeBase: тот требует
	 * отдельного ассета-класса, которого в проекте нет, поэтому
	 * ClientStartCameraShake не вызывался ни разу и тряски в игре
	 * не было вовсе, хотя поле FearShake в подсистеме есть.
	 *
	 * Amplitude — сантиметры, Duration — секунды.
	 */
	UFUNCTION(BlueprintCallable, Category = "Kvartira|Camera")
	void AddCameraShake(float Amplitude, float Duration);

	void StartFinalFall();

	/**
	 * Возврат камеры после концовки. StartFinalFall заваливает её набок,
	 * разворачивает героя на 150° и оставляет bFinalFall = true НАВСЕГДА —
	 * без этого сброса после «Пройти снова» игрок получал кривую камеру.
	 *
	 * Возвращает ЗАПОМНЕННЫЙ до падения взгляд (FallRestoreYaw), а не
	 * арифметически обратный поворот, поэтому от порядка вызовов не
	 * зависит. В HandleRestart всё равно вызывается ДО PlacePawnAtStart —
	 * иначе восстановленный взгляд перетрёт стартовый поворот.
	 */
	void EndFinalFall();

	bool IsFrozen() const { return bFrozen; }
	/** Игрок сейчас смотрит в глазок: E должна выводить, а не «искать цель». */
	bool IsInPeepholeView() const { return bInPeepholeView; }
	void SetFrozen(bool bNewFrozen);

	UCameraComponent* GetCamera() const { return Camera; }

	/** Контроллер назначает себя сам при Possess: в BeginPlay GetController() ещё null. */
	void SetKvController(AKvPlayerController* InController) { KvController = InController; }

	/** Высота глаз над полом в САНТИМЕТРАХ (1.65 м). */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float EyeHeight = 165.f;

protected:
	/** Классический ввод: оси и действия через UInputComponent. Ассеты не нужны. */
	void MoveForward(float Value);
	void MoveRight(float Value);
	void LookYaw(float Value);
	void LookPitch(float Value);
	void InteractPressed();
	void JournalPressed();
	void MutePressed();
	void PausePressed();
	void SprintStarted();
	void SprintStopped();

	/**
	 * Дыхание + шаг ОДНИМ расчётом. Две отдельные функции писали в
	 * Camera->SetRelativeLocation подряд, и вторая затирала первую:
	 * дыхание исчезало на ходу, а стоящий герой не дышал.
	 */
	void UpdateCameraMotion(float DeltaSeconds);

	/** Плавный разгон/торможение шага: MaxWalkSpeed интерполируется в Tick. */
	void UpdateMoveSpeed(float DeltaSeconds);

	/**
	 * Шаги. Считаются в Tick от реальной скорости, а не в MoveForward/
	 * MoveRight: при диагонали вызывались оба, бюджет тратился вдвое
	 * быстрее и шаг звучал чаще, чем шёл герой.
	 */
	void UpdateFootsteps(float DeltaSeconds);

	/** Завершение обратного перелёта из глазка: возврат управления и FOV. */
	void FinishPeepholeReturn();


	UPROPERTY(VisibleAnywhere, Category = "Kvartira") UCameraComponent* Camera = nullptr;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Move") float WalkSpeed = 160.f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Move") float SprintSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float LookSensitivity = 0.55f;   // множитель к дельте мыши в пикселях
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float BobAmplitude = 0.9f;
	/** Длина шага в см. Боб привязан к пройденному пути: цикл = 2 шага. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float BobStride = 72.f;

	/** Базовые и «панические» значения поля зрения. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float BaseFov = 88.f;
	/**
	 * Насколько FOV сжимается при максимальном страхе, градусы.
	 * Сужение поля зрения — самый честный физиологический признак
	 * паники: в опасности взгляд «туннелится». Дешевле и убедительнее
	 * любой пост-обработки, потому что меняет то, ЧТО видит игрок.
	 */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float FearFovNarrowing = 12.f;

private:
	AKvPlayerController* KvController = nullptr;

	float BobPhase = 0.f;
	/** Огибающая покачивания: плавный вход/выход, без щелчка на остановке. */
	float BobEnv = 0.f;
	float BreathPhase = 0.f;
	float BreathOffsetZ = 0.f;
	float BaseCameraZ = 77.f;
	float FinalFallStart = 0.f;

	// Тряска: амплитуда, сколько ещё длиться, сколько всего было задано.
	float ShakeAmplitude = 0.f;
	float ShakeTimeLeft = 0.f;
	float ShakeDuration = 0.f;
	float ShakePhase = 0.f;
	bool bSprinting = false;
	bool bFrozen = false;
	bool bFinalFall = false;
	/** Взгляд до падения. EndFinalFall возвращает ровно его. */
	float FallRestoreYaw = 0.f;
	/** Отложенный звук падения тела. Полем: локальный handle не отменить. */
	FTimerHandle FallSfxTimer;
	bool bInPeepholeView = false;

	FTransform PrePeepholeTransform;

	/**
	 * Плавный подъезд к глазку. Раньше камера телепортировалась к двери
	 * в одном кадре и обратно — рывок, который ловит даже неопытный глаз.
	 * Теперь 0.45 с перелёта с SmoothStep по позиции и повороту.
	 */
	/** Импульс мыши за кадр по Y — из него считается наклон. */
	float LookRoll = 0.f;
	/** Текущий сглаженный крен камеры, градусы. */
	float CamRoll = 0.f;

	/**
	 * Дрожь присутствия. Фигура не просто стоит в коридоре: когда она
	 * в кадре и близко, камера начинает мелко дрожать, а сердце
	 * подскакивает. Раньше её появление было чисто визуальным событием —
	 * ни телесной реакции, ни изменения управления.
	 */
	float PresenceTremor = 0.f;
	void UpdatePresenceTremor(float DeltaSeconds);
	/** Счётчик до следующего поиска фигуры (раз в 0.25 с, не каждый кадр). */
	float TremorScan = 0.f;
	/**
	 * Смещение дрожи присутствия, см. НЕ пишется в камеру сама:
	 * складывается в единственную запись позиции в UpdateCameraMotion.
	 * Второй SetRelativeLocation за кадр затирает дыхание и хедбоб —
	 * в этом проекте такая ошибка уже была.
	 */
	float PresenceOffsetX = 0.f;
	float PresenceOffsetZ = 0.f;
	/**
	 * Найденная фигура. Полем, а НЕ static внутри функции: static живёт
	 * дольше мира, и после рестарта указывал бы на актора прошлой сессии.
	 */
	TWeakObjectPtr<AKvCreature> TremorCreature;

	FVector PeepFromLoc;
	FRotator PeepFromRot;
	float PeepFromFov = 0.f;
	float PeepTargetFov = 0.f;
	FVector PeepTargetLoc;
	FRotator PeepTargetRot;
	float PeepBlend = 1.f;          // 1 = перелёт закончен
	bool bPeepBlending = false;
	/** Идёт ОБРАТНЫЙ перелёт: по его концу вернуть управление и FOV. */
	bool bPeepReturning = false;
	float PeepBlendFromAlpha = 0.f;
	float PrePeepholeFov = 88.f;
};
