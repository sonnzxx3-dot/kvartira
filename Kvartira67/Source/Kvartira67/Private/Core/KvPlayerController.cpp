#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Interaction/KvInteractable.h"
#include "UI/KvHud.h"
#include "Subsystems/KvHorrorSubsystem.h"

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

void AKvPlayerController::PlacePawnAtStart(const FVector& Location, const FRotator& Rotation)
{
	if (APawn* P = GetPawn())
	{
		P->SetActorLocationAndRotation(Location, FRotator(0.f, Rotation.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		SetControlRotation(FRotator(-4.f, Rotation.Yaw, 0.f));
	}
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

	FocusTimer += DeltaSeconds;

	// В оконном режиме без захвата мыши курсор может уплыть из окна — возвращаем его,
	// только если он действительно далеко от центра (иначе съедаем дельту Enhanced Input).
	if (!bShowMouseCursor && IsLocalController())
	{
		int32 VX = 0, VY = 0;
		float MX = 0.f, MY = 0.f;
		if (GetViewportSize(VX, VY) && VX > 0 && GetMousePosition(MX, MY))
		{
			const float DX = FMath::Abs(MX - VX * 0.5f);
			const float DY = FMath::Abs(MY - VY * 0.5f);
			if (DX > VX * 0.35f || DY > VY * 0.35f)
			{
				SetMouseLocation(VX / 2, VY / 2);
			}
		}
	}

	// 10 Гц достаточно: подсказка не должна мерцать, а перебор акторов — быть дешёвым
	if (!bInputLocked && FocusTimer > 0.1f)
	{
		FocusTimer = 0.f;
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

	// Пересобираем фокус немедленно: игрок мог нажать E сразу после поворота,
	// а троттлинг в Tick обновляет его только 10 раз в секунду.
	UpdateFocus();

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
