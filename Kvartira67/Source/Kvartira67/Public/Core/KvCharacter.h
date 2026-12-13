#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "KvCharacter.generated.h"

class UCameraComponent;
class USpringArmComponent;
class UCharacterMovementComponent;
class UInputMappingContext;
class UInputAction;
class AKvPlayerController;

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

	/** Ленивая загрузка IMC/IA: работает и до BeginPlay, и без Content-ассетов. */
	void EnsureInputActions();
	void AddMappingContext();

	/** Взгляд в глазок: камера переезжает к двери, управление замораживается. */
	void EnterPeepholeView(const FVector& EyeLocation, const FRotator& EyeRotation, float FovOverride);
	void ExitPeepholeView();

	/** Кинематографичная «съезжающая» камера для финала. */
	void StartFinalFall();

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
	void Move(const struct FInputActionValue& Value);
	void Look(const struct FInputActionValue& Value);
	void InteractPressed();
	void JournalPressed();
	void MutePressed();
	void PausePressed();
	void SprintStarted();
	void SprintStopped();

	void UpdateBreathing(float DeltaSeconds);
	void UpdateHeadBob(float DeltaSeconds);

	UPROPERTY(VisibleAnywhere, Category = "Kvartira") UCameraComponent* Camera = nullptr;

	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputMappingContext* DefaultMapping = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Move = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Look = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Interact = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Journal = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Mute = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Pause = nullptr;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Input") UInputAction* IA_Sprint = nullptr;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Move") float WalkSpeed = 160.f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Move") float SprintSpeed = 300.f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float LookSensitivity = 0.55f;   // множитель к дельте мыши в пикселях
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float BobAmplitude = 0.9f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Camera") float BobFrequency = 8.2f;

private:
	AKvPlayerController* KvController = nullptr;

	float BobPhase = 0.f;
	float BreathPhase = 0.f;
	float BreathOffsetZ = 0.f;
	float BaseCameraZ = 77.f;
	float FinalFallStart = 0.f;
	bool bSprinting = false;
	bool bFrozen = false;
	bool bFinalFall = false;
	bool bInPeepholeView = false;

	FTransform PrePeepholeTransform;
	float PrePeepholeFov = 88.f;
};
