#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Camera/CameraComponent.h"
#include "Interaction/KvInteractable.h"
#include "UI/KvHud.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Subsystems/KvStorySubsystem.h"
#include "World/KvDoorActor.h"
#include "World/KvFlickerLight.h"
#include "World/KvAtmosphere.h"
#include "World/KvApartmentSettings.h"
#include "Horror/KvCreature.h"
#include "Horror/KvPeepholeActor.h"

#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerStart.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AKvPlayerController::AKvPlayerController()
{
	PrimaryActorTick.bCanEverTick = true;
	bShowMouseCursor = false;
	// HUDClass — это член AGameModeBase, а не APlayerController.
	// У контроллера HUD создаётся из GameMode, поэтому здесь его не задают.
}

AKvCharacter* AKvPlayerController::GetKvCharacter()
{
	// GetPawn() и Cast каждый кадр — дорого; кэш обновляем при смене пешки.
	if (!CachedCharacter.IsValid() || CachedCharacter->GetController() != this)
	{
		CachedCharacter = Cast<AKvCharacter>(GetPawn());
	}
	return CachedCharacter.Get();
}

void AKvPlayerController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	CachedCharacter = Cast<AKvCharacter>(InPawn);
	if (CachedCharacter.IsValid())
	{
		CachedCharacter->SetKvController(this);
	}
}

void AKvPlayerController::OnUnPossess()
{
	CachedCharacter = nullptr;
	Super::OnUnPossess();
}

void AKvPlayerController::BeginPlay()
{
	Super::BeginPlay();

	FInputModeGameOnly Mode;
	Mode.SetConsumeCaptureMouseDown(true);
	SetInputMode(Mode);

	SetShowMouseCursor(false);

	// HUD рисуется Canvas-ом (AKvHud), виджеты не нужны

	// Концовку рисует HUD: без этой подписки финальная карточка не появится никогда.
	if (UKvStorySubsystem* Story = GetWorld() ? GetWorld()->GetSubsystem<UKvStorySubsystem>() : nullptr)
	{
		Story->OnEndingReached.AddDynamic(this, &AKvPlayerController::HandleEndingReached);
		Story->OnTaskChanged.AddDynamic(this, &AKvPlayerController::HandleTaskChanged);
		Story->OnChapterChanged.AddDynamic(this, &AKvPlayerController::HandleChapterChanged);
	}
}

void AKvPlayerController::HandleChapterChanged(EKvChapter NewChapter, int32 InClockMinutes)
{
	// Часы в HUD читаются напрямую из подсистемы, а вот титр главы —
	// нет: он был зашит строкой «ГЛАВА ПЕРВАЯ» и не менялся ни разу.
	FString Name;
	FString Card;
	switch (NewChapter)
	{
	case EKvChapter::Wake:
		Name = TEXT("Глава первая");
		Card = TEXT("До полуночи");
		break;
	case EKvChapter::FirstKnock:
		Name = TEXT("Глава вторая");
		Card = TEXT("Стук");
		break;
	case EKvChapter::Peephole:
		Name = TEXT("Глава третья");
		Card = TEXT("Кто там");
		break;
	case EKvChapter::Mirror:
		Name = TEXT("Глава четвёртая");
		Card = TEXT("Зеркало");
		break;
	case EKvChapter::Finale:
		Name = TEXT("Глава пятая");
		Card = TEXT("23:67");
		break;
	default:
		Name = TEXT("Глава");
		break;
	}

	AKvHud* H = GetKvHud();
	if (!H) return;

	H->SetChapterSubtitle(Name);

	// Титр показываем только на СОБЫТИЙНЫХ главах, а не на «Пробуждении»:
	// на старте его уже показал GameMode, и второй раз он наложится.
	if (!Card.IsEmpty() && NewChapter != EKvChapter::Wake)
	{
		H->ShowChapterCard(FText::FromString(Card), 4.2f);

		// Титр главы был беззвучен: самый «дорогой» визуальный момент
		// игры (медленное проявление, тонкая линия) читался как надпись
		// поверх кадра. Короткий выдох дома ставит точку в конце главы.
		if (UWorld* W = GetWorld())
		{
			if (UKvHorrorSubsystem* HS = W->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->PlayChapterBreathe();
			}
		}
	}
}

void AKvPlayerController::HandleTaskChanged(FName TaskId, bool bDone)
{
	// Реагируем только на ВЫПОЛНЕНИЕ. Новую задачу игрок и так увидит
	// в журнале, а вот закрытую — нет, если не открыть J.
	if (!bDone) return;

	UKvStorySubsystem* Story = GetWorld() ? GetWorld()->GetSubsystem<UKvStorySubsystem>() : nullptr;
	if (!Story) return;

	FString Text;
	for (const FKvTask& T : Story->GetTasks())
	{
		if (T.Id == TaskId) { Text = T.Text.ToString(); break; }
	}
	if (Text.IsEmpty()) return;

	if (AKvHud* H = GetKvHud())
	{
		H->ShowTaskDone(Text);
	}

	// Тихий щелчок: слуховая отметка, что действие засчитано. Тот же
	// процедурный тик, что и у часов, — он уже есть и не требует ассета.
	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayClockTick();
	}
}

void AKvPlayerController::HandleEndingReached(EKvEnding Ending)
{
	bEndingReached = true;
	SetInputLocked(true);
	if (AKvHud* H = GetKvHud())
	{
		H->ShowEndingCard(Ending);
	}

	// Карточка ложилась на экран в абсолютной тишине: стингер, гул и
	// удар тела уже отзвучали, а дальше — четыре секунды, в которых
	// не происходит ничего. Низкий уходящий тон закрывает эту дыру.
	if (UWorld* W = GetWorld())
	{
		if (UKvHorrorSubsystem* HS = W->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->PlayEndingTone();
		}
	}
}

void AKvPlayerController::PlacePawnAtStart(const FVector& Location, const FRotator& Rotation)
{
	if (APawn* P = GetPawn())
	{
		P->SetActorLocationAndRotation(Location, FRotator(0.f, Rotation.Yaw, 0.f), false, nullptr, ETeleportType::TeleportPhysics);
		SetControlRotation(FRotator(-4.f, Rotation.Yaw, 0.f));
	}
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
		GetViewportSize(VX, VY);   // возвращает void, не bool
		if (VX > 0 && VY > 0 && GetMousePosition(MX, MY))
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

		// Видимость проверяем ВСЕГДА. Раньше стояло «if (Dot < 0.995f)» —
		// то есть когда объект почти точно по центру взгляда, трасса
		// пропускалась. А это ровно тот случай, когда герой стоит вплотную
		// к стене: дверь соседней комнаты попадала в 5.7° и открывалась
		// насквозь. Экономия одного рейкаста не стоит дырявых стен.
		FHitResult Hit;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(KvInteractVis), false, Chr);
		Params.AddIgnoredActor(A);
		Params.bReturnPhysicalMaterial = false;

		// Трассируем в точку взаимодействия, но разрешаем лучу недолетать
		// на толщину объекта. Дверь рисует полотно толщиной 8 см, а точка
		// взаимодействия у неё — на ручке: без допуска луч упирался в
		// собственное полотно двери и возвращал «стену» вместо двери.
		const float Skin = FMath::Max(12.f, A->GetSimpleCollisionRadius() * 0.6f);
		const FVector Dir = (Target - Eye).GetSafeNormal();
		const FVector TraceTo = Target - Dir * FMath::Min(Skin, Dist * 0.5f);

		if (GetWorld()->LineTraceSingleByChannel(Hit, Eye, TraceTo, ECC_Visibility, Params))
		{
			continue;   // между глазом и объектом что-то есть — стена
		}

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

	// В режиме глазка игрок смотрит наружу — фокуса там нет по определению.
	// E здесь обязана просто отвести камеру, иначе игрок застревает навсегда.
	if (Chr->IsInPeepholeView())
	{
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AKvPeepholeActor> It(W); It; ++It)
			{
				It->PullBack();
				break;
			}
		}
		if (AKvHud* H = GetKvHud()) H->SetPrompt(FText::GetEmpty());
		return;
	}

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

void AKvPlayerController::StartOver()
{
	if (!bEndingReached) return;

	// «Пройти снова» без перезагрузки уровня: OpenLevel в PIE/на безымянной карте
	// ненадёжен, а сбросить состояние мира мы можем сами.
	UWorld* W = GetWorld();
	if (!W) return;

	bEndingReached = false;
	SetInputLocked(false);
	if (AKvHud* H = GetKvHud())
	{
		H->HideEndingCard();
		// Новая игра тоже начинается из черноты. Без этого после финальной
		// карточки экран мгновенно отдавал готовую спальню — и весь
		// «просыпаюсь и не понимаю, где я» разваливался на первом кадре.
		H->RestartStartFade();
	}

	// свет и двери — в исходное положение
	for (TActorIterator<AKvDoorActor> It(W); It; ++It)
	{
		It->SetOpen(false, true);
	}
	for (TActorIterator<AKvFlickerLight> It(W); It; ++It)
	{
		It->RestoreBrightness();
	}
	for (TActorIterator<AKvCreature> It(W); It; ++It)
	{
		It->Vanish();
	}
	for (TActorIterator<AKvPeepholeActor> It(W); It; ++It)
	{
		// ЗДЕСЬ НЕ PullBack. PullBack запускает плавный обратный перелёт
		// камеры на 0.45 с, а мы через несколько строк телепортируем героя
		// в спальню. Итог: камера полсекунды летит из двери к старой
		// позиции, потом прыгает в спальню — двойной рывок на рестарте.
		// Нужен жёсткий сброс, без анимации.
		It->ForceClose();
	}

	// звук и страх — в исходное: иначе сердцебиение финала продолжит стучать
	// в тихой спальне новой игры
	if (UKvHorrorSubsystem* Horror = W->GetSubsystem<UKvHorrorSubsystem>())
	{
		Horror->ResetHorror();
	}

	// сюжет заново
	if (UKvStorySubsystem* Story = W->GetSubsystem<UKvStorySubsystem>())
	{
		Story->ResetStory();
		Story->StartStory();
	}

	// Герой на старт. Берём настройку проекта — она знает про спальню.
	// Раньше здесь был цикл по ЛЮБОМУ PlayerStart: дефолтный с карты в (0,0,0)
	// уводил игрока за пределы квартиры при каждом рестарте.
	FVector StartLoc(254.f, 1005.f, 95.f);
	FRotator StartRot(0.f, 0.f, 0.f);

	if (const UKvApartmentSettings* S = GetDefault<UKvApartmentSettings>())
	{
		if (!S->PlayerStartLocation.IsNearlyZero())
		{
			StartLoc = S->PlayerStartLocation;
			StartRot = S->PlayerStartRotation;
		}
	}
	// Наш собственный PlayerStart главнее всего.
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		if (It->ActorHasTag(TEXT("KV_PlayerStart"))
			|| It->GetActorNameOrLabel().Contains(TEXT("KV_PlayerStart")))
		{
			StartLoc = It->GetActorLocation();
			StartRot = It->GetActorRotation();
			break;
		}
	}
	// ПОРЯДОК ВАЖЕН, И ИМЕННО ТАКОЙ: сначала выводим героя из падения,
	// потом ставим на старт.
	//
	// EndFinalFall возвращает взгляд, который был ДО падения. Если
	// звать его после PlacePawnAtStart, он перетирает стартовый поворот:
	// игрок, у зеркала смотревший под углом, после «Пройти снова»
	// просыпался в постели с этим же углом вместо StartRot. Наш дефолт
	// из DefaultGame.ini — ноль, и любой другой угол уводит героя
	// глядеть в стену спальни.
	if (AKvCharacter* Chr = GetKvCharacter())
	{
		// Обязательно ДО SetFrozen: EndFinalFall сам возвращает камеру из
		// «финального падения» (иначе она остаётся заваленной набок навсегда).
		Chr->EndFinalFall();
		Chr->SetFrozen(false);
		if (Chr->GetCamera()) Chr->GetCamera()->bUsePawnControlRotation = true;
	}

	PlacePawnAtStart(StartLoc, StartRot);
	if (AKvHud* H = GetKvHud())
	{
		// ПОДПИСЬ НАД КАРТОЧКОЙ — ТОЖЕ С ПЕРВОГО КАДРА.
		//
		// Карточка «До полуночи» рисуется с подписью ChapterName, а её
		// ставит только HandleChapterChanged. ResetStory присваивает
		// Chapter = Wake НАПРЯМУЮ, без Broadcast, а SetCurrentChapter(Wake)
		// вышел бы по «NewChapter == Chapter». Значит делегат не придёт,
		// и над новой игрой висело бы «ГЛАВА ПЯТАЯ» из прошлой концовки.
		H->SetChapterSubtitle(TEXT("Глава первая"));
		H->ShowChapterCard(FText::FromString(TEXT("До полуночи")), 6.f);
	}

	// Тот же выдох, что и в первой игре. Экран сейчас идёт из черноты
	// (RestartStartFade), поэтому звук ставим через 1.0 с — когда титр
	// уже виден, а не в темноте.
	if (UWorld* GW = GetWorld())
	{
		GW->GetTimerManager().ClearTimer(RestartChapterSfxHandle);
		GW->GetTimerManager().SetTimer(RestartChapterSfxHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UWorld* W2 = GetWorld();
			if (!W2) return;
			if (UKvHorrorSubsystem* HS = W2->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->PlayChapterBreathe();
			}
		}), 1.0f, false);
	}
}

void AKvPlayerController::TogglePause()
{
	// В финале пауза не нужна — там карточка концовки.
	if (bEndingReached) return;

	const bool bNow = !UGameplayStatics::IsGamePaused(this);
	UGameplayStatics::SetGamePaused(this, bNow);
	SetShowMouseCursor(bNow);

	// ВАЖНО: здесь был FInputModeUIOnly. Он забирает клавиатуру у персонажа,
	// и Esc переставал доходить — игра оставалась на паузе НАВСЕГДА, лечилась
	// только выходом. GameAndUI оставляет клавиши игре.
	if (bNow)
	{
		FInputModeGameAndUI Mode;
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		Mode.SetHideCursorDuringCapture(false);
		SetInputMode(Mode);
	}
	else
	{
		FInputModeGameOnly Mode;
		Mode.SetConsumeCaptureMouseDown(true);
		SetInputMode(Mode);
	}
}
