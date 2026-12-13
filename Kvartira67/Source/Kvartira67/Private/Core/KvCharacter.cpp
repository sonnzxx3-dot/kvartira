#include "Core/KvCharacter.h"
#include "Core/KvPlayerController.h"
#include "Core/KvInputConfig.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Interaction/KvInteractable.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AKvCharacter::AKvCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	GetCapsuleComponent()->InitCapsuleSize(0.28f, 1.72f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->MaxWalkSpeed = WalkSpeed;
	Move->MaxAcceleration = 14.f;
	Move->BrakingDecelerationWalking = 22.f;
	Move->GroundFriction = 9.f;
	Move->AirControl = 0.f;
	Move->JumpZVelocity = 0.f;
	Move->NavAgentProps.bCanJump = false;
	Move->NavAgentProps.bCanCrouch = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, EyeHeight - 1.72f));
	BaseCameraZ = EyeHeight - 1.72f;
	Camera->bUsePawnControlRotation = true;
	Camera->FieldOfView = 88.f;
	Camera->PostProcessBlendWeight = 1.f;

	GetMesh()->SetVisibility(false, true);
}

void AKvCharacter::BeginPlay()
{
	Super::BeginPlay();

	KvController = Cast<AKvPlayerController>(GetController());
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));

	// мягкий старт: герой «приходит в себя» на кровати
	SetFrozen(true);
	FTimerHandle H;
	FTimerDelegate WakeDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		SetFrozen(false);
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>()) HS->UnfreezeBreathing();
	});
	GetWorldTimerManager().SetTimer(H, WakeDelegate, 1.0f, false);

	if (!DefaultMapping || !IA_Move || !IA_Look || !IA_Interact)
	{
		DefaultMapping = UKvInputConfig::LoadDefaultMapping();
		IA_Move     = IA_Move     ? IA_Move     : UKvInputConfig::GetAction(UKvInputConfig::MoveActionName);
		IA_Look     = IA_Look     ? IA_Look     : UKvInputConfig::GetAction(UKvInputConfig::LookActionName);
		IA_Interact = IA_Interact ? IA_Interact : UKvInputConfig::GetAction(UKvInputConfig::InteractActionName);
		IA_Journal  = IA_Journal  ? IA_Journal  : UKvInputConfig::GetAction(UKvInputConfig::JournalActionName);
		IA_Mute     = IA_Mute     ? IA_Mute     : UKvInputConfig::GetAction(UKvInputConfig::MuteActionName);
		IA_Pause    = IA_Pause    ? IA_Pause    : UKvInputConfig::GetAction(UKvInputConfig::PauseActionName);
		IA_Sprint   = IA_Sprint   ? IA_Sprint   : UKvInputConfig::GetAction(UKvInputConfig::SprintActionName);
	}
}

void AKvCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			if (DefaultMapping) Sub->AddMappingContext(DefaultMapping, 0);
		}
	}

	UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(PlayerInputComponent);
	if (!EIC) return;

	if (IA_Move)     EIC->BindAction(IA_Move,     ETriggerEvent::Triggered, this, &AKvCharacter::Move);
	if (IA_Look)     EIC->BindAction(IA_Look,     ETriggerEvent::Triggered, this, &AKvCharacter::Look);
	if (IA_Interact) EIC->BindAction(IA_Interact, ETriggerEvent::Started,   this, &AKvCharacter::InteractPressed);
	if (IA_Journal)  EIC->BindAction(IA_Journal,  ETriggerEvent::Started,   this, &AKvCharacter::JournalPressed);
	if (IA_Mute)     EIC->BindAction(IA_Mute,     ETriggerEvent::Started,   this, &AKvCharacter::MutePressed);
	if (IA_Pause)    EIC->BindAction(IA_Pause,    ETriggerEvent::Started,   this, &AKvCharacter::PausePressed);
	if (IA_Sprint)
	{
		EIC->BindAction(IA_Sprint, ETriggerEvent::Started,   this, &AKvCharacter::SprintStarted);
		EIC->BindAction(IA_Sprint, ETriggerEvent::Completed, this, &AKvCharacter::SprintStopped);
	}
}

void AKvCharacter::Move(const FInputActionValue& Value)
{
	const FVector2D Axis = Value.Get<FVector2D>();
	if (bFrozen || Axis.IsNearlyZero()) return;

	AddMovementInput(GetActorForwardVector(), Axis.Y);
	AddMovementInput(GetActorRightVector(), Axis.X);

	// шаги идут в сабсистему звука/страха: слышимость зависит от скорости
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->RegisterFootstep(FMath::Sqrt(Axis.SizeSquared()) * (bSprinting ? 1.4f : 1.0f));
	}
}

void AKvCharacter::Look(const FInputActionValue& Value)
{
	if (bFrozen) return;
	const FVector2D V = Value.Get<FVector2D>();
	AddControllerYawInput(V.X * LookSensitivity);
	// AddControllerPitchInput(+) смотрит вниз, а мышь вверх должна поднимать взгляд
	AddControllerPitchInput(-V.Y * LookSensitivity);
}

void AKvCharacter::InteractPressed()
{
	if (bFrozen) return;
	if (KvController) KvController->TryInteract();
}

void AKvCharacter::JournalPressed()
{
	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Story->ToggleJournal();
	}
}

void AKvCharacter::MutePressed()
{
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->ToggleMute();
	}
}

void AKvCharacter::PausePressed()
{
	if (KvController) KvController->TogglePause();
}

void AKvCharacter::SprintStarted()
{
	bSprinting = true;
	GetCharacterMovement()->MaxWalkSpeed = SprintSpeed;
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>()) HS->ModifyHeartRate(0.12f);
}

void AKvCharacter::SprintStopped()
{
	bSprinting = false;
	GetCharacterMovement()->MaxWalkSpeed = WalkSpeed;
}

void AKvCharacter::SetFrozen(bool bNewFrozen)
{
	bFrozen = bNewFrozen;
	if (bFrozen)
	{
		GetCharacterMovement()->StopMovementImmediately();
	}
}

void AKvCharacter::EnterPeepholeView(const FVector& EyeLocation, const FRotator& EyeRotation, float FovOverride)
{
	PrePeepholeTransform = GetActorTransform();
	PrePeepholeFov = Camera->FieldOfView;
	SetFrozen(true);
	Camera->FieldOfView = FovOverride;
	Camera->SetWorldLocationAndRotation(EyeLocation, EyeRotation);
}

void AKvCharacter::ExitPeepholeView()
{
	Camera->FieldOfView = PrePeepholeFov;
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));
	SetFrozen(false);
}

void AKvCharacter::StartFinalFall()
{
	bFinalFall = true;
	SetFrozen(true);
}

void AKvCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Story->TickStory(DeltaSeconds, GetActorLocation(), Camera->GetComponentLocation(), Camera->GetForwardVector());
	}

	if (bFinalFall)
	{
		const FVector Loc = Camera->GetRelativeLocation();
		Camera->SetRelativeLocation(FVector(Loc.X, Loc.Y, Loc.Z - DeltaSeconds * 0.35f));
		Camera->SetRelativeRotation(FRotator(Camera->GetRelativeRotation().Pitch - DeltaSeconds * 9.f, 0.f, 0.f));
		return;
	}

	UpdateBreathing(DeltaSeconds);
	if (!bFrozen) UpdateHeadBob(DeltaSeconds);
}

void AKvCharacter::UpdateBreathing(float DeltaSeconds)
{
	if (!Camera || bFrozen) return;

	UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>();
	const float Fear = HS ? HS->GetFear() : 0.f;
	const float Rate = FMath::Lerp(0.22f, 1.1f, Fear);
	BreathPhase += DeltaSeconds * Rate * 2.f * PI;
	const float Ampl = FMath::Lerp(0.004f, 0.016f, Fear);
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ + FMath::Sin(BreathPhase) * Ampl));
}

void AKvCharacter::UpdateHeadBob(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	const float Norm = FMath::Clamp(Speed / FMath::Max(WalkSpeed, 0.01f), 0.f, 1.6f);
	BobPhase += DeltaSeconds * BobFrequency * Norm;

	const float Lateral = FMath::Sin(BobPhase) * BobAmplitude * Norm;
	Camera->SetRelativeLocation(Camera->GetRelativeLocation() + FVector(0.f, Lateral * 0.6f, 0.f));
}
