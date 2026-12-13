#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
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

	/** Поставить пешку в известную точку старта (если карта пустая). */
	UFUNCTION(BlueprintCallable) void PlacePawnAtStart(const FVector& Location, const FRotator& Rotation);
	virtual void Tick(float DeltaSeconds) override;
	virtual void SetupInputComponent() override;

	/** Ищет ближайший интерактивный объект в конусе взгляда и пытается с ним взаимодействовать. */
	void TryInteract();

	UFUNCTION(BlueprintCallable) void TogglePause();
	UFUNCTION(BlueprintCallable) void SetInputLocked(bool bLocked);

	AKvCharacter* GetKvCharacter() const;

	/** Дальность взаимодействия в метрах. В веб-срезе — 2.4 м. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Interact") float InteractRange = 2.4f;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Interact") float InteractConeDot = 0.92f;

	AKvHud* GetKvHud() const;

protected:
	void OnMouseMove(float DeltaX, float DeltaY);

private:
	float FocusTimer = 0.f;
	AActor* FocusedActor = nullptr;
	TScriptInterface<IKvInteractable> FocusedInteractable;
	TWeakObjectPtr<AActor> FocusedWeak;

	void UpdateFocus();
	bool bInputLocked = false;
};
