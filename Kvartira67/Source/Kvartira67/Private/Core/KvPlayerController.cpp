#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Interaction/KvInteractable.h"
#include "UI/KvHud.h"
#include "Subsystems/KvHorrorSubsystem.h"

#include "Blueprint/UserWidget.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

AKvPlayerController::AKvPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = false;
	HUDClass = AKvHud::StaticClass();
}

AKvCharacter* AKvPlayerController::GetKvCharacter() const
{
	return Cast<AKvCharacter>(GetPawn());
}

void AKvPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameOnly Mode;
	Mode.SetConsumeCaptureMouseDown(true);
	SetInputMode(Mode);

	SetShowMouseCursor(false);

	// HUD рисуется Canvas-ом (AKvHud), виджеты не нужны
}

void AKvPlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Raw input заодно со Enhanced Input: точка-прицел не может «уйти» из центра.
	InputComponent->BindAxisKey(EKeys::MouseX, this, &AKvPlayerController::OnMouseMove);
	InputComponent->BindAxisKey(EKeys::MouseY, this, &AKvPlayerController::OnMouseMove);
}

void AKvPlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	// между кадрами удерживаем курсор в центре: точка прицела — это центр экрана
	if (!bShowMouseCursor && IsLocalController())
	{
		int32 VX = 0, VY = 0;
		if (GetViewportSize(VX, VY) && VX > 0)
		{
			SetMouseLocation(VX / 2, VY / 2);
		}
	}

	if (!bInputLocked)
	{
		UpdateFocus();
	}
}

void AKvPlayerController::OnMouseMove(float DeltaX, float DeltaY)
{
	(void)DeltaX; (void)DeltaY;
}

void AKvPlayerController::SetInputLocked(bool bLocked)
{
	bInputLocked = bLocked;
	if (bLocked)
	{
		FocusedActor = nullptr;
		FocusedWeak.Reset();
		FocusedInteractable = nullptr;
	}
}

void AKvPlayerController::UpdateFocus()
{
	AKvCharacter* Chr = GetKvCharacter();
	if (!Chr || !Chr->GetCamera()) return;

	const FVector Eye = Chr->GetCamera()->GetComponentLocation();
	const FVector Fwd = Chr->GetCamera()->GetForwardVector();

	AActor* Best = nullptr;
	TScriptInterface<IKvInteractable> BestIface;
	float BestScore = -1.f;

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* A = *It;
		if (!A || A == Chr) continue;
		TScriptInterface<IKvInteractable> IF = A;
		if (!IF) continue;
		if (!IKvInteractable::Execute_CanInteract(A, Chr)) continue;

		const FVector Target = IKvInteractable::Execute_GetInteractLocation(A);
		const FVector To = Target - Eye;
		const float Dist = To.Size();
		if (Dist > InteractRange) continue;

		const float Dot = FVector::DotProduct(To.GetSafeNormal(), Fwd);
		if (Dot < InteractConeDot) continue;

		const float Score = Dot - Dist * 0.01f;
		if (Score > BestScore)
		{
			BestScore = Score;
			Best = A;
			BestIface = IF;
		}
	}

	FocusedActor = Best;
	FocusedInteractable = BestIface;
	FocusedWeak = Best;

	if (AKvHud* H = GetKvHud())
	{
		if (Best) H->SetPrompt(IKvInteractable::Execute_GetPromptText(Best));
		else H->SetPrompt(FText::GetEmpty());
	}
}

void AKvPlayerController::TryInteract()
{
	AKvCharacter* Chr = GetKvCharacter();
	if (!Chr) return;

	if (!FocusedActor || !FocusedWeak.IsValid())
	{
		// пересобираем фокус немедленно: игрок мог нажать E сразу после поворота
		UpdateFocus();
	}

	AActor* Target = FocusedWeak.Get();
	if (!Target) return;

	IKvInteractable::Execute_Interact(Target, Chr);
}

AKvHud* AKvPlayerController::GetKvHud() const
{
	return Cast<AKvHud>(GetHUD());
}

void AKvPlayerController::TogglePause()
{
	const bool bNow = !UGameplayStatics::IsGamePaused(this);
	UGameplayStatics::SetGamePaused(this, bNow);
	SetShowMouseCursor(bNow);

	if (bNow)
	{
		FInputModeUIOnly Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
	}
	else
	{
		FInputModeGameOnly Mode;
		Mode.SetConsumeCaptureMouseDown(true);
		SetInputMode(Mode);
	}
}
