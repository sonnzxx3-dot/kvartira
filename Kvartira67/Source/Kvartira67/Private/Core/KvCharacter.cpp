#include "Core/KvCharacter.h"
#include "Core/KvPlayerController.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Interaction/KvInteractable.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Components/InputComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "EngineUtils.h"                    // TActorIterator
#include "Horror/KvCreature.h"              // дрожь присутствия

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
	Camera->FieldOfView = BaseFov;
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

}

void AKvCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	Super::SetupPlayerInputComponent(PlayerInputComponent);

	if (!PlayerInputComponent) return;

	// Классический ввод через именованные оси/действия.
	// Оси и клавиши описаны в Config/DefaultInput.ini — так W даёт +1, а S даёт -1.
	// BindAxisKey здесь не годится: он вернул бы +1 и на W, и на S.
	PlayerInputComponent->BindAxis(TEXT("MoveForward"), this, &AKvCharacter::MoveForward);
	PlayerInputComponent->BindAxis(TEXT("MoveRight"),   this, &AKvCharacter::MoveRight);
	PlayerInputComponent->BindAxis(TEXT("Turn"),        this, &AKvCharacter::LookYaw);
	PlayerInputComponent->BindAxis(TEXT("LookUp"),      this, &AKvCharacter::LookPitch);

	PlayerInputComponent->BindAction(TEXT("Interact"), IE_Pressed,  this, &AKvCharacter::InteractPressed);
	PlayerInputComponent->BindAction(TEXT("Journal"),  IE_Pressed,  this, &AKvCharacter::JournalPressed);
	// bExecuteWhenPaused: в меню паузы прямо написано «M — звук», а без
	// этого флага действие на паузе не приходит — игрок жмёт M в паузе
	// и ничего не происходит. Звук — единственное, что в паузе вообще
	// имеет смысл переключать.
	PlayerInputComponent->BindAction(TEXT("Mute"),     IE_Pressed,  this, &AKvCharacter::MutePressed)
		.bExecuteWhenPaused = true;
	// bExecuteWhenPaused обязателен: по умолчанию действия на паузе НЕ приходят,
	// и второй Esc не мог снять паузу — игрок оставался в замороженной игре.
	PlayerInputComponent->BindAction(TEXT("Pause"), IE_Pressed, this, &AKvCharacter::PausePressed)
		.bExecuteWhenPaused = true;
	PlayerInputComponent->BindAction(TEXT("Sprint"),   IE_Pressed,  this, &AKvCharacter::SprintStarted);
	PlayerInputComponent->BindAction(TEXT("Sprint"),   IE_Released, this, &AKvCharacter::SprintStopped);

}

void AKvCharacter::MoveForward(float Value)
{
	if (bFrozen || FMath::IsNearlyZero(Value)) return;
	AddMovementInput(GetActorForwardVector(), Value);
}

void AKvCharacter::MoveRight(float Value)
{
	if (bFrozen || FMath::IsNearlyZero(Value)) return;
	AddMovementInput(GetActorRightVector(), Value);
}

void AKvCharacter::LookYaw(float Value)
{
	if (bFrozen || FMath::IsNearlyZero(Value)) return;
	// MouseX приходит в пикселях за кадр — AddControllerYawInput ждёт «единицы»
	AddControllerYawInput(Value * LookSensitivity * 0.10f);

	// Запоминаем «сколько мыши за кадр»: из этого получится наклон камеры.
	// Наклон считаем именно от ВВОДА, а не от разницы yaw-ов между кадрами:
	// разница срывается в момент телепорта и у глазка, а ввод — нет.
	LookRoll = Value;
}

void AKvCharacter::LookPitch(float Value)
{
	if (bFrozen || FMath::IsNearlyZero(Value)) return;
	// мышь вверх должна поднимать взгляд: AddControllerPitchInput(+) смотрит вниз,
	// поэтому ось LookUp в DefaultInput.ini объявлена с Scale=-1.
	AddControllerPitchInput(Value * LookSensitivity * 0.10f);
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
	// Во время финального падения HUD не рисует журнал (панель просто
	// не попадает в кадр), но ToggleJournal всё равно срабатывал:
	// переключалось состояние и играл звук панели поверх последней
	// сцены. Клавиша молчит, если герой уже лежит.
	// В глазке журнал тоже не рисуется (HUD уходит в маску), но звук
	// панели срабатывал бы поверх ватной тишины у двери.
	if (bFrozen || bInPeepholeView) return;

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

		// ОБРАТНАЯ СВЯЗЬ ОБЯЗАТЕЛЬНА.
		// M переключал звук молча, и когда игрок случайно задевал клавишу
		// в темноте, он оставался в полной тишине и не понимал, что
		// случилось: то ли дом замер, то ли звук выключен. В хорроре,
		// где тишина — часть замысла, это неотличимо одно от другого.
		if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
		{
			Story->ShowToast(FText::FromString(HS->IsMuted()
				? TEXT("Звук выключен")
				: TEXT("Звук включён")));
		}
	}
}

void AKvCharacter::PausePressed()
{
	if (!KvController) KvController = Cast<AKvPlayerController>(GetController());
	if (KvController) KvController->TogglePause();
}

void AKvCharacter::SprintStarted()
{
	// MaxWalkSpeed здесь НЕ ставим. Оно интерполируется в Tick: при
	// мгновенном 160 -> 300 герой «прыгает» вперёд на первом же кадре,
	// и в медленном хорроре это читается как телепорт темпа. Плавный
	// разгон за ~0.25 с даёт ощущение веса.
	bSprinting = true;
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>()) HS->ModifyHeartRate(0.12f);
}

void AKvCharacter::SprintStopped()
{
	bSprinting = false;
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

	// FOV тоже переливаем вместе с позицией: раньше он прыгал 88 -> 92
	// в первом же кадре, пока камера ещё летела. Глаз цепляется за такие
	// вещи сильнее, чем за сам перелёт.
	PeepFromFov = Camera->FieldOfView;
	PeepTargetFov = FovOverride;

	// НЕ телепорт. Запоминаем старт и цель, а перелёт делаем в Tick —
	// 0.45 секунды, SmoothStep. Рывок камеры на полтора метра читается
	// как переключение камеры, а не как «я прижался к двери».
	PeepFromLoc = Camera->GetComponentLocation();
	PeepFromRot = Camera->GetComponentRotation();
	PeepTargetLoc = EyeLocation;
	PeepTargetRot = EyeRotation;
	PeepBlend = 0.f;
	bPeepBlending = true;
}

void AKvCharacter::ExitPeepholeView()
{
	if (!bInPeepholeView) return;

	// Тело возвращаем сразу: капсула должна стоять там, где игрок её
	// оставил, независимо от того, как долго идёт перелёт камеры.
	SetActorTransform(PrePeepholeTransform, false, nullptr, ETeleportType::TeleportPhysics);

	// Обратный перелёт. Без него «отойти от глазка» было рывком из двери
	// в спальню — резче, чем вход, потому что расстояние больше.
	//
	// НИКАКОГО SetTimer с локальным FTimerHandle: такой таймер нечем
	// отменить. Если игрок за это время выйдет в меню или начнёт новую
	// игру, лямбда прилетит в чужую сессию — ровно тот класс бага, от
	// которого в этом проекте уже пришлось избавляться семь раз.
	// Перелёт считается в Tick и сам знает, когда закончился.
	bPeepBlending = true;
	PeepBlend = 0.f;
	PeepFromLoc = Camera->GetComponentLocation();
	PeepFromRot = Camera->GetComponentRotation();

	const FVector BodyLoc = PrePeepholeTransform.GetLocation()
		+ FVector(0.f, 0.f, BaseCameraZ + GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
	PeepTargetLoc = BodyLoc;
	PeepTargetRot = FRotator(-4.f, PrePeepholeTransform.Rotator().Yaw, 0.f);
	PeepFromFov = Camera->FieldOfView;
	PeepTargetFov = PrePeepholeFov;

	// Знак «идёт обратный перелёт»: Tick по нему поймёт, что по завершении
	// надо вернуть управление, а не просто остановить камеру у глазка.
	bPeepReturning = true;
}

void AKvCharacter::AbortPeepholeView()
{
	bPeepBlending = false;
	bPeepReturning = false;
	PeepBlend = 1.f;

	if (!bInPeepholeView) return;

	bInPeepholeView = false;
	if (Camera)
	{
		Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));
		Camera->bUsePawnControlRotation = true;
	}
	// SetFrozen снимаем здесь же: если рестарт прервётся исключением,
	// игрок не останется парализованным навсегда.
	SetFrozen(false);
}

void AKvCharacter::FinishPeepholeReturn()
{
	if (!Camera) return;

	Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));
	// FOV здесь НЕ присваиваем. При установке в BaseFov был бы скачок
	// с глазкового 92 на 88 в одном кадре, а дальше его всё равно
	// подхватит UpdateCameraMotion своим FInterpTo. Пусть догоняет
	// плавно от текущего значения — без единого шва.
	Camera->bUsePawnControlRotation = true;
	bInPeepholeView = false;
	bPeepBlending = false;
	bPeepReturning = false;
	SetFrozen(false);

	if (AController* C = GetController())
	{
		C->SetControlRotation(FRotator(-4.f, PrePeepholeTransform.Rotator().Yaw, 0.f));
	}
}

void AKvCharacter::StartFinalFall()
{
	bFinalFall = true;
	FinalFallStart = GetWorld()->GetTimeSeconds();
	SetFrozen(true);
	// камера должна «осесть» — управление взглядом здесь уже не нужно
	Camera->bUsePawnControlRotation = false;

	// Запоминаем исходный взгляд: EndFinalFall вернёт ровно его, а не
	// арифметическую компенсацию. Так порядок вызовов на рестарте
	// перестаёт иметь значение — это надёжнее любых -150°.
	if (AController* Ctrl = GetController())
	{
		FallRestoreYaw = Ctrl->GetControlRotation().Yaw;
	}

	// ОСЕДАНИЕ — ЛИЦОМ В КОМНАТУ, А НЕ В СТЕНУ.
	// Герой стоит вплотную к зеркалу (X=6.09 при стене X=6.2), поэтому
	// падение с сохранением взгляда давало камеру, уткнутую в стену:
	// игрок видел только пол и обои, а фигура, которая в этот момент
	// входит в комнату, оставалась у него за спиной и не попадала
	// в кадр НИКОГДА. Кульминация игры проходила без монстра.
	//
	// Разворачиваем упавшего на 150°: он оседает на пол лицом к комнате,
	// и фигура оказывается прямо в поле зрения — то есть ровно то, что
	// обещает реплика «В зеркале стоит не ты».
	if (AController* Ctrl = GetController())
	{
		const FRotator Cur = Ctrl->GetControlRotation();
		// 150°, не 180: строго назад — читается как «камеру развернули
		// скриптом». 150° оставляет диагональ, будто он повернул голову.
		Ctrl->SetControlRotation(FRotator(Cur.Pitch, Cur.Yaw + 150.f, 0.f));
	}

	// Тело оседает на пол — со звуком. Раньше падение было полностью
	// беззвучным: камера уезжала вниз, а слух не получал ничего.
	// Ставим не сразу, а через 0.4 с: сначала подкос, потом пол.
	// Таймер — ПОЛЕМ. Локальный FTimerHandle нечем отменить, и после
	// рестарта он сыграл бы удар тела посреди тихой спальни.
	if (UWorld* W = GetWorld())
	{
		const FVector Here = GetActorLocation();
		W->GetTimerManager().ClearTimer(FallSfxTimer);
		W->GetTimerManager().SetTimer(FallSfxTimer, [this, Here]()
		{
			if (!GetWorld()) return;
			if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->PlayBodyFall(Here);
			}
		}, 0.4f, false);
	}
}

void AKvCharacter::EndFinalFall()
{
	bFinalFall = false;
	FinalFallStart = 0.f;

	// Отложенный удар тела снимаем: если игрок успел нажать «Пройти снова»
	// раньше, чем прошли 0.4 с, звук прилетел бы в новую игру.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(FallSfxTimer);
	}
	if (Camera)
	{
		Camera->SetRelativeLocation(FVector(0.f, 0.f, BaseCameraZ));
		Camera->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));
		Camera->bUsePawnControlRotation = true;
	}
	// Крен сбрасываем вместе с падением: иначе после концовки камера
	// унаследует завал из FinalFall, а горизонт останется наклонённым
	// на всё время новой игры.
	LookRoll = 0.f;
	CamRoll = 0.f;
	if (AController* Ctrl = GetController())
	{
		// Yaw здесь НЕ трогаем.
		//
		// Сначала я откатывал его на 150° назад (компенсация разворота
		// из StartFinalFall) — и этим ломал рестарт: в HandleRestart
		// EndFinalFall вызывается ПОСЛЕ PlacePawnAtStart, то есть
		// вычитал 150° из уже правильного стартового yaw. Герой
		// просыпался в постели, глядя в стену в полутора метрах.
		//
		// Правильное разделение: StartFinalFall разворачивает, а
		// возвращать взгляд должен тот, кто ставит героя на место, —
		// PlacePawnAtStart со своим StartRot. Здесь сбрасываем только
		// то, что принадлежит падению: наклон и крен.
		const FRotator Cur = Ctrl->GetControlRotation();
		// Восстанавливаем ЗАПОМНЕННЫЙ взгляд, а не вычитаем 150°.
		// Любая арифметика здесь зависела бы от порядка вызовов
		// относительно PlacePawnAtStart — и уже один раз на этом
		// сломала рестарт.
		Ctrl->SetControlRotation(FRotator(-4.f, FallRestoreYaw, 0.f));
	}
	// оседающая камера успела прижать тело — возвращаем нормальную высоту
	if (UCharacterMovementComponent* MoveComp = GetCharacterMovement())
	{
		MoveComp->SetMovementMode(MOVE_Walking);
	}
	SetFrozen(false);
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

	// У глазка камера стоит жёстко: ни дыхания, ни шага. Но ПЕРЕЛЁТ
	// к глазку и обратно — плавный, и живёт он здесь, в Tick.
	if (bInPeepholeView)
	{
		if (bPeepBlending)
		{
			PeepBlend = FMath::Min(1.f, PeepBlend + DeltaSeconds / 0.45f);
			const float T = FMath::SmoothStep(0.f, 1.f, PeepBlend);
			// Покомпонентно, а не FMath::Lerp(FRotator, FRotator, T).
			// Две причины: такой Lerp требует глобального
			// operator*(float, FRotator), которого может не оказаться в
			// вашей версии движка (а ошибка сборки — худший исход), и он
			// не идёт кратчайшим путём по углу: при переходе через 180°
			// камера крутанулась бы назад, через полный оборот.
			const FRotator Rot(
				FMath::Lerp(PeepFromRot.Pitch, PeepTargetRot.Pitch, T),
				FMath::LerpAngle(PeepFromRot.Yaw, PeepTargetRot.Yaw, T),
				FMath::LerpAngle(PeepFromRot.Roll, PeepTargetRot.Roll, T));

			// VInterpTo здесь не годится: он зависит от DeltaSeconds и
			// скорость «плавала» бы с FPS. Поэтому явный lerp по T.
			const FVector Loc(
				FMath::Lerp(PeepFromLoc.X, PeepTargetLoc.X, T),
				FMath::Lerp(PeepFromLoc.Y, PeepTargetLoc.Y, T),
				FMath::Lerp(PeepFromLoc.Z, PeepTargetLoc.Z, T));

			Camera->SetWorldLocationAndRotation(Loc, Rot);
			Camera->FieldOfView = FMath::Lerp(PeepFromFov, PeepTargetFov, T);
			if (PeepBlend >= 1.f)
			{
				bPeepBlending = false;
				// Обратный перелёт закончился — вернуть управление в том же
				// кадре, без таймеров и отложенных лямбд.
				if (bPeepReturning) FinishPeepholeReturn();
			}
		}
		return;
	}

	// Дрожь присутствия — ДО камеры: она только выставляет смещение,
	// а применяется оно в единственной записи позиции ниже.
	UpdatePresenceTremor(DeltaSeconds);
	UpdateCameraMotion(DeltaSeconds);
	UpdateFootsteps(DeltaSeconds);
	// Разгон шага — ПОСЛЕДНИМ: во время падения и глазка герой не
	// должен разгоняться вообще.
	UpdateMoveSpeed(DeltaSeconds);
}

void AKvCharacter::UpdateFootsteps(float DeltaSeconds)
{
	// Шаг считается ОТ РЕАЛЬНОЙ СКОРОСТИ, один раз за кадр.
	//
	// Раньше RegisterFootstep звали из MoveForward и из MoveRight, а при
	// движении по диагонали срабатывают оба — бюджет шага тратился вдвое
	// быстрее, и герой «топал» при каждом перекосе стика, даже не двигаясь
	// вперёд. Теперь источник один и он физически честный.
	if (bFrozen || bInPeepholeView) return;

	const float Speed = GetVelocity().Size2D();
	if (Speed < 8.f) return;                  // стоим или дёргаемся на месте

	UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>();
	if (!HS) return;

	// Именно Speed/WalkSpeed, а не 1.0: спринт в 300 против 160 в ходьбе
	// даёт вдвое больший расход бюджета, то есть вдвое частый шаг.
	const float Norm = FMath::Clamp(Speed / FMath::Max(WalkSpeed, 1.f), 0.f, 2.f);
	HS->RegisterFootstep(Norm * DeltaSeconds);
}

void AKvCharacter::UpdatePresenceTremor(float DeltaSeconds)
{
	if (!Camera) return;

	// Ищем фигуру раз в несколько кадров, а не каждый: каст по акторам
	// в Tick — это то, чего в медленной хоррор-игре быть не должно.
	TremorScan -= DeltaSeconds;
	if (TremorScan <= 0.f)
	{
		TremorScan = 0.25f;
		TremorCreature = nullptr;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AKvCreature> It(W); It; ++It)
			{
				if (It->IsManifested()) { TremorCreature = *It; break; }
			}
		}
	}

	float Target = 0.f;
	if (AKvCreature* C = TremorCreature.Get())
	{
		const FVector Eye = Camera->GetComponentLocation();
		const FVector To = C->GetActorLocation() - Eye;
		const float Dist = To.Size();

		// «В кадре» — конус примерно 60°: дрожь включается только когда
		// игрок её действительно видит, иначе это выглядело бы как
		// случайные толчки управления.
		const float Dot = FVector::DotProduct(To.GetSafeNormal(), Camera->GetForwardVector());
		const bool bInView = Dot > 0.5f;

		if (bInView && Dist < 900.f)
		{
			// Ближе 9 м: от 0 на 9 м до 1 на 2 м. Не 1 в упор — чтобы
			// на самом близком расстоянии не трясло как при ударе.
			Target = FMath::Clamp((900.f - Dist) / 700.f, 0.f, 1.f);
		}
	}

	PresenceTremor = FMath::FInterpTo(PresenceTremor, Target, DeltaSeconds, 2.5f);
	if (PresenceTremor <= 0.01f)
	{
		PresenceOffsetX = 0.f;
		PresenceOffsetZ = 0.f;
		return;
	}

	// Мелкая дрожь 4 Гц, амплитуда до 0.35 см: это на грани восприятия,
	// и именно поэтому работает — мозг ловит её как «руки трясутся»,
	// а не как «камеру трясут».
	//
	// Смещение НЕ пишется в камеру здесь. Оно возвращается полями и
	// складывается в единственную запись позиции в UpdateCameraMotion.
	// Второй SetRelativeLocation за кадр затирает дыхание и хедбоб —
	// ровно эта ошибка уже была в проекте, комментарий о ней до сих
	// пор висит в UpdateCameraMotion.
	const float P = GetWorld()->GetTimeSeconds();
	PresenceOffsetX = FMath::Sin(P * 24.f) * PresenceTremor * 0.35f;
	PresenceOffsetZ = FMath::Sin(P * 31.f + 2.1f) * PresenceTremor * 0.30f;

	// И сердце — вверх. Фигура в кадре это адреналин, а не просто
	// ещё одна текстура.
	if (PresenceTremor > 0.35f)
	{
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->ModifyHeartRate(DeltaSeconds * 0.35f * PresenceTremor);
		}
	}
}

void AKvCharacter::UpdateMoveSpeed(float DeltaSeconds)
{
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		const float Target = bSprinting ? SprintSpeed : WalkSpeed;
		// 8 в кадр: разгон ~0.25 с, торможение такое же. Резче — снова
		// рывок, плавнее — герой «вязнет» и не слушается Shift.
		Move->MaxWalkSpeed = FMath::FInterpTo(Move->MaxWalkSpeed, Target, DeltaSeconds, 8.f);
	}
}

void AKvCharacter::UpdateCameraMotion(float DeltaSeconds)
{
	if (!Camera) return;

	const bool bMoving = GetVelocity().Size2D() >= 1.f;

	// --- дыхание: успокаивается, когда идёшь; частота растёт со страхом
	if (!bFrozen)
	{
		UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>();
		const float Fear = HS ? HS->GetFear() : 0.f;
		const float Rate = FMath::Lerp(0.22f, 1.1f, Fear);
		BreathPhase += DeltaSeconds * Rate * 2.f * PI;
		const float Ampl = FMath::Lerp(0.35f, 1.5f, Fear);   // см
		BreathOffsetZ = FMath::Sin(BreathPhase) * Ampl;
	}

	// --- шаг: только на ходу
	//
	// ПОКАЧИВАНИЕ ГОЛОВЫ И ЗВУК ШАГА — ОДИН РИТМ.
	// Раньше боб шёл от фиксированной частоты 8.2 рад/с (2.61 Гц при
	// ходьбе), а шаг звучал по бюджету 72 см на шаг (2.22 Гц на 160 см/с):
	// голова качалась на 18% чаще, чем ступала нога. На спринте боб
	// разгонялся линейно (до 4.17 Гц), а шаг — нет (2.7 Гц), и там
	// расхождение росло до 55%. Глаз и ухо живут в одном теле, и когда
	// они врут друг другу, тело перестаёт чувствоваться своим.
	//
	// Привязываем фазу к ПРОЙДЕННОМУ ПУТИ, а не ко времени: полный цикл
	// боба — два шага, шаг — 72 см. Любая скорость, любой страх — и
	// качание всегда совпадает со стуком подошвы.
	float BobZ = 0.f;
	float BobY = 0.f;
	if (!bFrozen && bMoving)
	{
		const float Speed = GetVelocity().Size2D();
		const float Norm = FMath::Clamp(Speed / FMath::Max(WalkSpeed, 0.01f), 0.f, 1.6f);
		if (BobPhase == 0.f)
		{
			// первый шаг после остановки не должен «пружинить» с середины
			BobPhase = FMath::FRandRange(0.f, 2.f * PI);
		}
		// Длина шага — ТА ЖЕ, что у звука: WalkSpeed * бюджет шага.
		// На страхе 0.85 шаг звучит каждые 43 см — и голова качается
		// с циклом 86 см, а не 144. Формула бюджета живёт в одном месте
		// (GetStepBudget), поэтому разъехаться снова не может.
		float Stride = BobStride;
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			Stride = FMath::Max(20.f, WalkSpeed * HS->GetStepBudget(HS->GetFear()));
		}
		BobPhase += (DeltaSeconds * Speed / Stride) * PI;
		BobZ = FMath::Sin(BobPhase * 2.f) * BobAmplitude * Norm;
		BobY = FMath::Sin(BobPhase) * BobAmplitude * 0.6f * Norm;
	}

	// ПЛАВНАЯ ОСТАНОВКА.
	// При отпускании клавиши bMoving становится false, и BobZ/BobY
	// обнулялись в один кадр: амплитуда 0.9 см пропадала мгновенно,
	// камера «щёлкала» вверх — заметнее всего на полушаге, когда голова
	// шла вниз. Теперь наружу идёт сглаженная огибающая: 0.55 при ходьбе,
	// затухание за ~3 кадра, поэтому шаг «догорает» на месте.
	BobEnv = FMath::FInterpTo(BobEnv, (bFrozen || !bMoving) ? 0.f : 1.f, DeltaSeconds, 9.f);
	BobZ *= BobEnv;
	BobY *= BobEnv;

	// --- тряска: затухающая, с разными фазами по осям
	float ShakeX = 0.f;
	float ShakeY = 0.f;
	float ShakeZ = 0.f;
	if (ShakeTimeLeft > 0.f)
	{
		ShakeTimeLeft = FMath::Max(0.f, ShakeTimeLeft - DeltaSeconds);
		ShakePhase += DeltaSeconds * 42.f;      // ~6.7 Гц — тяжёлая дрожь

		// Огибающая: резкий вход, плавный выход. Квадрат даёт «удар».
		const float T = ShakeDuration > 0.f ? ShakeTimeLeft / ShakeDuration : 0.f;
		const float Env = T * T * ShakeAmplitude;

		ShakeX = FMath::Sin(ShakePhase) * Env;
		ShakeY = FMath::Sin(ShakePhase * 0.83f + 1.7f) * Env * 0.6f;
		ShakeZ = FMath::Sin(ShakePhase * 1.21f + 0.4f) * Env * 0.8f;
	}

	// --- поле зрения сжимается от страха ---
	// Только когда камера под управлением персонажа: у глазка свой FOV,
	// и перезаписывать его отсюда нельзя, иначе туннель «дёрнется».
	if (Camera->bUsePawnControlRotation)
	{
		UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>();
		const float F = HS ? FMath::Clamp(HS->GetFear(), 0.f, 1.f) : 0.f;
		const float TargetFov = BaseFov - F * FearFovNarrowing;
		// Плавно, чтобы не превращалось в рывок при мгновенном испуге.
		Camera->FieldOfView = FMath::FInterpTo(Camera->FieldOfView, TargetFov, DeltaSeconds, 1.4f);
	}

	// ВАЖНО: одна запись за кадр, из суммы. Раньше UpdateBreathing и
	// UpdateHeadBob вызывались подряд и оба делали SetRelativeLocation —
	// второй затирал первый. Из-за этого дыхание пропадало на ходу,
	// а стоящий герой «не дышал» после первой же остановки.
	// --- наклон от поворота (mouse roll) ---
	// Классическая деталь шутеров: при быстром взгляде в сторону горизонт
	// кренится на пару градусов, и картинка читается как «камера в руках»,
	// а не как жёстко приваренная. Без этого даже идеальный хедбоб
	// ощущается деревянным.
	//
	// Затухание быстрое (12 в кадр), ограничение 2.2°: больше — уже
	// «пьяный» крен. Наклон не накапливается, поэтому смотреть в стену
	// и крутиться на месте безопасно.
	const float RollTarget = FMath::Clamp(LookRoll * 0.055f, -2.2f, 2.2f);
	LookRoll = 0.f;
	CamRoll = FMath::FInterpTo(CamRoll, RollTarget, DeltaSeconds, 12.f);

	// Дрожь присутствия считается в UpdatePresenceTremor, но прибавляется
	// ЗДЕСЬ — единственной записью за кадр.
	Camera->SetRelativeLocation(FVector(
		ShakeX + PresenceOffsetX,
		BobY + ShakeY,
		BaseCameraZ + BreathOffsetZ + BobZ + ShakeZ + PresenceOffsetZ));

	// Наклон ПИШЕТСЯ В CONTROL ROTATION, а не в камеру.
	// Это принципиально: при bUsePawnControlRotation камера каждый кадр
	// берёт вращение из контроллера и любой SetRelativeRotation затирает.
	// Позицию камеры так затирать нельзя (контроллер её не трогает),
	// а вращение — обязательно через контроллер. Ровно та же ловушка,
	// из-за которой в этом проекте уже был баг с глазком.
	if (AController* Ctrl = GetController(); Ctrl && Camera->bUsePawnControlRotation)
	{
		const FRotator Cur = Ctrl->GetControlRotation();
		Ctrl->SetControlRotation(FRotator(Cur.Pitch, Cur.Yaw, CamRoll));
	}
	else
	{
		// у глазка и финального падения вращением владеет другой код
		CamRoll = 0.f;
	}
}

void AKvCharacter::AddCameraShake(float Amplitude, float Duration)
{
	if (Amplitude <= 0.f || Duration <= 0.f) return;

	// Новый испуг не отменяет старый, а складывается: если фигура шагнула
	// сразу после хлопка двери, тряска должна быть сильнее, а не начинаться
	// заново с той же амплитудой.
	ShakeAmplitude = FMath::Max(ShakeAmplitude, Amplitude);
	ShakeTimeLeft = FMath::Max(ShakeTimeLeft, Duration);
	ShakeDuration = FMath::Max(ShakeDuration, Duration);
}
