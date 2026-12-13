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
#include "Engine/LocalPlayer.h"
#include "InputActionValue.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AKvCharacter::AKvCharacter()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PrePhysics;

	// UE — сантиметры: радиус 34, полувысота 88 (рост 176). Ошибка здесь = камера в полу.
	GetCapsuleComponent()->InitCapsuleSize(34.f, 88.f);

	bUseControllerRotationYaw = true;
	bUseControllerRotationPitch = false;
	bUseControllerRotationRoll = false;

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bOrientRotationToMovement = false;
	Move->MaxWalkSpeed = WalkSpeed;                 // 160 см/с — медленный шаг
	Move->MaxAcceleration = 900.f;
	Move->BrakingDecelerationWalking = 1200.f;
	Move->GroundFriction = 9.f;
	Move->AirControl = 0.f;
	Move->JumpZVelocity = 0.f;
	Move->NavAgentProps.bCanJump = false;
	Move->NavAgentProps.bCanCrouch = false;

	Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("Camera"));
	Camera->SetupAttachment(GetCapsuleComponent());
	// центр капсулы на 88 см от пола, глаза — на 165: смещение 77 см
	BaseCameraZ = EyeHeight - 88.f;
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));
	Camera->bUsePawnControlRotation = true;
	Camera->FieldOfView = 88.f;
	Camera->PostProcessBlendWeight = 1.f;

	GetMesh()->SetVisibility(false, true);
}

void AKvCharacter::BeginPlay()
{
	Super::BeginPlay();

	KvController = Cast<AKvPlayerController>(GetController());
	BaseCameraZ = EyeHeight - 88.f;
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));

	// мягкий старт: герой «приходит в себя» на кровати
	SetFrozen(true);
	FTimerHandle H;
	FTimerDelegate WakeDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		SetFrozen(false);
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>()) HS->UnfreezeBreathing();
	});
	GetWorld()->GetTimerManager().SetTimer(H, WakeDelegate, 1.0f, false);

	// Контекст управления нужен до первой привязки, а привязка идёт раньше BeginPlay.
	// Поэтому грузим здесь и ещё раз — лениво — из SetupPlayerInputComponent.
	EnsureInputActions();
	AddMappingContext();
}

void AKvCharacter::EnsureInputActions()
{
	// Идемпотентно: если ассеты уже есть (Blueprint подставил), ничего не трогаем.
	if (!DefaultMapping) DefaultMapping = UKvInputConfig::LoadDefaultMapping();
	if (!IA_Move)     IA_Move     = UKvInputConfig::GetAction(UKvInputConfig::MoveActionName);
	if (!IA_Look)     IA_Look     = UKvInputConfig::GetAction(UKvInputConfig::LookActionName);
	if (!IA_Interact) IA_Interact = UKvInputConfig::GetAction(UKvInputConfig::InteractActionName);
	if (!IA_Journal)  IA_Journal  = UKvInputConfig::GetAction(UKvInputConfig::JournalActionName);
	if (!IA_Mute)     IA_Mute     = UKvInputConfig::GetAction(UKvInputConfig::MuteActionName);
	if (!IA_Pause)    IA_Pause    = UKvInputConfig::GetAction(UKvInputConfig::PauseActionName);
	if (!IA_Sprint)   IA_Sprint   = UKvInputConfig::GetAction(UKvInputConfig::SprintActionName);
}

void AKvCharacter::AddMappingContext()
{
	if (!DefaultMapping) return;

	if (APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Sub = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			// уже добавлен? AddMappingContext идемпотентен по (context, priority), но
			// лишние вызовы копят стек — проверим явно.
			Sub->RemoveMappingContext(DefaultMapping);
			Sub->AddMappingContext(DefaultMapping, 0);
		}
	}
}

void AKvCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	// ВАЖНО: движок вызывает этот метод РАНЬШЕ BeginPlay. Если действия ещё не
	// загружены, все BindAction молча пропускаются и герой не двигается вообще.
	EnsureInputActions();
	AddMappingContext();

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

	// Mouse2D отдаёт дельту в ПИКСЕЛЯХ за кадр (10..60). AddControllerYawInput ждёт
	// доли градуса, поэтому пиксели умножаем на малый коэффициент. Без этого камера
	// делает оборот на 180° за один взмах.
	const float Scale = LookSensitivity * 0.10f;
	AddControllerYawInput(V.X * Scale);
	// AddControllerPitchInput(+) смотрит вниз, а мышь вверх должна поднимать взгляд
	AddControllerPitchInput(-V.Y * Scale);
}

void AKvCharacter::InteractPressed()
{
	// У глазка персонаж «заморожен», но E обязана отводить камеру — иначе тупик.
	if (bFrozen && !bInPeepholeView) return;

	// Страховка: пешка могла быть заспавнена до Possess, тогда BeginPlay не увидел контроллер.
	if (!KvController) KvController = Cast<AKvPlayerController>(GetController());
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
	if (!KvController) KvController = Cast<AKvPlayerController>(GetController());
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

	// Камера привязана к управлению (bUsePawnControlRotation) — пока не отключить,
	// любой SetWorldLocation будет перетёрт контроллером в тот же кадр.
	Camera->bUsePawnControlRotation = false;
	bInPeepholeView = true;
	Camera->FieldOfView = FovOverride;
	Camera->SetWorldLocationAndRotation(EyeLocation, EyeRotation);
}

void AKvCharacter::ExitPeepholeView()
{
	Camera->FieldOfView = PrePeepholeFov;
	Camera->bUsePawnControlRotation = true;
	bInPeepholeView = false;
	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));
	SetFrozen(false);
}

void AKvCharacter::StartFinalFall()
{
	bFinalFall = true;
	FinalFallStart = GetWorld()->GetTimeSeconds();
	SetFrozen(true);
	// камера должна «осесть» — управление взглядом здесь уже не нужно
	Camera->bUsePawnControlRotation = false;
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
		// «Съезжающая» камера: приседаем и заваливаемся набок. Камеру двигаем
		// относительно капсулы — так она не отрывается от тела.
		const float T = FMath::Clamp(GetWorld()->GetTimeSeconds() - FinalFallStart, 0.f, 4.f);
		Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ - T * 22.f));
		Camera->SetRelativeRotation(FRotator(-T * 6.f, 0.f, T * 7.f));
		return;
	}

	// У глазка камера стоит жёстко: ни дыхания, ни шага.
	if (bInPeepholeView) return;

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
	const float Ampl = FMath::Lerp(0.35f, 1.5f, Fear);   // см
	BreathOffsetZ = FMath::Sin(BreathPhase) * Ampl;

	// В покое камера дышит; при ходьбе к дыханию добавляется шаг (см. UpdateHeadBob).
	if (GetVelocity().Size2D() < 1.f)
	{
		Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ + BreathOffsetZ));
	}
}

void AKvCharacter::UpdateHeadBob(float DeltaSeconds)
{
	const float Speed = GetVelocity().Size2D();
	const float Norm = FMath::Clamp(Speed / FMath::Max(WalkSpeed, 0.01f), 0.f, 1.6f);
	BobPhase += DeltaSeconds * BobFrequency * Norm;

	// Смещение считается ОТ базовой высоты каждый кадр: если прибавлять к текущему,
	// камера уползает вверх/вбок за несколько секунд ходьбы.
	const float Z = FMath::Sin(BobPhase * 2.f) * BobAmplitude * 1.0f * Norm;
	const float Y = FMath::Sin(BobPhase) * BobAmplitude * 0.6f * Norm;
	// Камера смотрит по контроллеру (bUsePawnControlRotation), поэтому крена здесь нет —
	// только смещение: вверх-вниз и чуть вбок.
	Camera->SetRelativeLocation(FVector(0.f, Y, BaseCameraZ + BreathOffsetZ + Z));
}
