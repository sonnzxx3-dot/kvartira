#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "Core/KvTypes.h"
#include "Interaction/KvInteractable.h"
#include "KvPlayerController.generated.h"

class AKvCharacter;
class AKvHud;

/**
 * Контроллер одного игрока: жёсткий захват мыши, луч взаимодействия из центра экрана,
 * HUD (субтитры, дневник, часы) и пауза.
 */
UCLASS()
class KVARTIRA67_API AKvPlayerController : public APlayerController
{
	GENERATED_BODY()

public:
	AKvPlayerController();

	virtual void BeginPlay() override;
	virtual void OnPossess(APawn* InPawn) override;
	virtual void OnUnPossess() override;

	/** Поставить пешку в известную точку старта (если карта пустая). */
	UFUNCTION(BlueprintCallable) void PlacePawnAtStart(const FVector& Location, const FRotator& Rotation);
	virtual void Tick(float DeltaSeconds) override;

	/** Ищет ближайший интерактивный объект в конусе взгляда и пытается с ним взаимодействовать. */
	void TryInteract();

	UFUNCTION(BlueprintCallable) void TogglePause();
	UFUNCTION(BlueprintCallable) void StartOver();

	/** Финальная карточка уже на экране: Enter — заново, Esc — выход. */
	UFUNCTION(BlueprintCallable) bool IsEndingReached() const { return bEndingReached; }
	UFUNCTION(BlueprintCallable) void SetInputLocked(bool bLocked);

	AKvCharacter* GetKvCharacter();

	/** Дальность взаимодействия, в САНТИМЕТРАХ (2.4 м). */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Interact") float InteractRange = 240.f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Interact") float InteractConeDot = 0.92f;

	AKvHud* GetKvHud() const;

private:
	UFUNCTION() void HandleEndingReached(EKvEnding Ending);

	/**
	 * Задача изменилась. До этой подписки FKvTaskChanged бродкастился
	 * в пустоту: игрок выполнял сюжетное действие и не получал ни звука,
	 * ни строки — галочка появлялась только в журнале по клавише J.
	 */
	UFUNCTION() void HandleTaskChanged(FName TaskId, bool bDone);

	/**
	 * Сменилась глава. До этой подписки FKvChapterChanged бродкастился
	 * в пустоту, а титр всегда писал «ГЛАВА ПЕРВАЯ», хотя сюжет проходит
	 * пять глав. Игрок не понимал, что продвинулся.
	 */
	UFUNCTION() void HandleChapterChanged(EKvChapter NewChapter, int32 InClockMinutes);

	TWeakObjectPtr<AKvCharacter> CachedCharacter;
	bool bEndingReached = false;
	float FocusTimer = 0.f;
	/** Выдох под титром после «Пройти снова» (после проявления из черноты). */
	FTimerHandle RestartChapterSfxHandle;
	AActor* FocusedActor = nullptr;
	TScriptInterface<IKvInteractable> FocusedInteractable;
	TWeakObjectPtr<AActor> FocusedWeak;

	void UpdateFocus();
	bool bInputLocked = false;
};
