#include "Core/KvGameMode.h"
#include "Kvartira67.h"
#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "UI/KvHud.h"
#include "World/KvApartmentBuilder.h"
#include "World/KvRoomVolume.h"
#include "World/KvAtmosphere.h"
#include "Horror/KvCreature.h"
#include "World/KvApartmentSettings.h"

#include "Engine/World.h"
#include "GameFramework/PlayerStart.h"
#include "GameFramework/Pawn.h"
#include "Components/BoxComponent.h"
#include "Engine/DirectionalLight.h"
#include "Engine/SkyLight.h"
#include "Components/SkyAtmosphereComponent.h"
#include "Engine/ExponentialHeightFog.h"
#include "Engine/StaticMeshActor.h"
#include "Engine/StaticMesh.h"
#include "Components/StaticMeshComponent.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

AKvGameMode::AKvGameMode()
{
	DefaultPawnClass = AKvCharacter::StaticClass();
	PlayerControllerClass = AKvPlayerController::StaticClass();
	bStartPlayersAsSpectators = false;
	BuilderClass = AKvApartmentBuilder::StaticClass();

	// HUDClass объявлен в AGameModeBase — здесь ему и место. В APlayerController
	// такого поля нет, поэтому строку оттуда пришлось убрать.
	HUDClass = AKvHud::StaticClass();
}

void AKvGameMode::EnsurePlayableWorld()
{
	UWorld* W = GetWorld();
	if (!W) return;

	// Настройка из Project Settings имеет приоритет над дефолтом в классе.
	const UKvApartmentSettings* Settings = GetDefault<UKvApartmentSettings>();
	const bool bBuild = Settings ? Settings->bAutoBuildApartment : bAutoBuildApartment;
	if (!bBuild) return;

	// 1) квартира: если на карте нет ни одного билдера — строим
	bool bHasBuilder = false;
	for (TActorIterator<AKvApartmentBuilder> It(W); It; ++It) { bHasBuilder = true; break; }
	if (!bHasBuilder)
	{
		// SpawnCollisionHandling::AlwaysSpawn — иначе в пустой карте с дефолтным
		// полом спавн может «не пройти» из-за пересечений.
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Класс билдера можно переопределить в Project Settings.
		UClass* UseClass = BuilderClass ? BuilderClass.Get() : AKvApartmentBuilder::StaticClass();
		if (Settings && !Settings->BuilderClass.IsNull())
		{
			if (UClass* Loaded = Settings->BuilderClass.LoadSynchronous()) UseClass = Loaded;
		}
		AKvApartmentBuilder* Builder = W->SpawnActor<AKvApartmentBuilder>(UseClass, FTransform::Identity, Params);

		// Строим немедленно: к моменту ChoosePlayerStart пол и стены должны быть,
		// иначе герой появляется в пустоте и проваливается вниз.
		if (Builder) Builder->BuildApartment();
	}

	// 1.4) ГАСИМ ДЕФОЛТНЫЙ ДЕНЬ КАРТЫ.
	// Пустой уровень UE создаёт DirectionalLight + SkyAtmosphere + SkyLight с
	// ярким синим небом. Наша ночь (KvAtmosphere) не может их перебить: небо
	// рисуется атмосферой с интенсивностью солнца, и в полночь было светло как днём.
	// Без этого шага «23:47» в HUD и голубое небо на экране — одно и то же время.
	{
		int32 KilledLights = 0;
		for (TActorIterator<ADirectionalLight> It(W); It; ++It)
		{
			// Наш лунный свет живёт внутри AKvAtmosphere, поэтому отдельные
			// DirectionalLight на карте — всегда дефолтные. Гасим.
			It->Destroy();
			++KilledLights;
		}
		for (TActorIterator<ASkyAtmosphere> It(W); It; ++It) { It->Destroy(); }
		for (TActorIterator<ASkyLight> It(W); It; ++It)      { It->Destroy(); }
		// Экспоненциальный туман карты тоже дефолтный: наш живёт в KvAtmosphere.
		for (TActorIterator<AExponentialHeightFog> It(W); It; ++It) { It->Destroy(); }

		// Облака из дефолтной карты: на скриншоте они видны в списке акторов
		// и дают дневное небо даже после гашения солнца.
		for (TActorIterator<AActor> It(W); It; ++It)
		{
			if (It->GetClass()->GetName().Contains(TEXT("VolumetricCloud")))
			{
				It->Destroy();
			}
		}

		// Скай-сфера из дефолтной карты: серый шар размером с мир, изнутри он
		// и даёт тот самый ровный синеватый фон вместо черноты за окнами.
		for (TActorIterator<AStaticMeshActor> It(W); It; ++It)
		{
			bool bIsSky = It->GetActorNameOrLabel().Contains(TEXT("SkySphere"));
			if (!bIsSky)
			{
				// Актор, созданный движком без метки, ловим по имени меша:
				// дефолтная карта использует /Engine/EngineMeshes/SM_SkySphere.
				if (const UStaticMeshComponent* SMC = It->GetStaticMeshComponent())
				{
					if (const UStaticMesh* Mesh = SMC->GetStaticMesh())
					{
						bIsSky = Mesh->GetName().Contains(TEXT("SkySphere"));
					}
				}
			}
			// Наша квартира строится ПОСЛЕ этого блока, поэтому здесь ещё
			// нет ни одного нашего меша — можно гасить смело.
			if (bIsSky) It->Destroy();
		}

		if (KilledLights > 0)
		{
			UE_LOG(LogKvartira, Log, TEXT("атмосфера: погашено %d дефолтных DirectionalLight с карты"), KilledLights);
		}
	}

	// 1.5) атмосфера: туман, лунный свет, пост-процесс
	bool bHasAtmosphere = false;
	for (TActorIterator<AKvAtmosphere> It(W); It; ++It) { bHasAtmosphere = true; break; }
	if (!bHasAtmosphere)
	{
		W->SpawnActor<AKvAtmosphere>(AKvAtmosphere::StaticClass(), FVector::ZeroVector, FRotator::ZeroRotator);
	}

	// 2) комнаты: для триггеров «вошёл в коридор/спальню»
	bool bHasRooms = false;
	for (TActorIterator<AKvRoomVolume> It(W); It; ++It) { bHasRooms = true; break; }
	if (!bHasRooms)
	{
		struct FR { const TCHAR* Id; FVector Center; FVector Extent; };
		const FR Rooms[] = {
			{ TEXT("living"),  FVector(250.f, 225.f, 140.f), FVector(250.f, 225.f, 140.f) },
			{ TEXT("hall"),    FVector(100.f, 900.f, 140.f), FVector(100.f, 450.f, 140.f) },
			{ TEXT("kitchen"), FVector(400.f, 700.f, 140.f), FVector(200.f, 250.f, 140.f) },
			{ TEXT("bedroom"), FVector(410.f, 1150.f, 140.f),FVector(210.f, 200.f, 140.f) },
			{ TEXT("bath"),    FVector(-130.f, 780.f, 140.f),FVector(130.f, 180.f, 140.f) },
			{ TEXT("stair"),   FVector(100.f, 1575.f, 260.f),FVector(250.f, 225.f, 260.f) },
		};
		for (const FR& R : Rooms)
		{
			AKvRoomVolume* V = W->SpawnActor<AKvRoomVolume>(AKvRoomVolume::StaticClass(), R.Center, FRotator::ZeroRotator);
			if (!V) continue;
			V->RoomId = FName(R.Id);
			V->Bounds->SetBoxExtent(R.Extent);
		}
	}

	// 3) Стартовая точка. Важно: PlayerStart нужен ДО первого спавна пешки,
	//    иначе движок родит её в (0,0,0) — в пустоте под полом.
	StartLocation = FVector(254.f, 1005.f, 95.f);
	StartRotation = FRotator(0.f, 0.f, 0.f);

	// ПРИОРИТЕТ (и это была главная причина «игрок снаружи»):
	//   1) настройка проекта — она знает про спальню;
	//   2) PlayerStart, но только НАШ (KV_PlayerStart) или лежащий внутри квартиры;
	//   3) дефолт в коде.
	//
	// Раньше код брал ЛЮБОЙ найденный PlayerStart и затирал им настройку.
	// Дефолтная карта UE содержит свой PlayerStart в (0,0,0) — вне квартиры
	// и под полом. Игрок честно телепортировался туда, отсюда и вид снаружи.
	const bool bSettingsOverride = Settings && !Settings->PlayerStartLocation.IsNearlyZero();
	if (bSettingsOverride)
	{
		StartLocation = Settings->PlayerStartLocation;
		StartRotation = Settings->PlayerStartRotation;
	}

	// Квартира занимает примерно X -2.6..6.2, Y 0..18 (в метрах). Всё, что за
	// этими пределами, — не наш PlayerStart.
	auto InsideApartment = [](const FVector& P)
	{
		return P.X > -300.f && P.X < 700.f && P.Y > -100.f && P.Y < 1850.f;
	};

	bool bHasStart = false;
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		const FVector Loc = It->GetActorLocation();
		// Метка ставится только под WITH_EDITOR, поэтому проверяем и тег.
		const bool bIsOurs = It->GetActorNameOrLabel().Contains(TEXT("KV_PlayerStart"))
			|| It->ActorHasTag(TEXT("KV_PlayerStart"));

		// Настройка проекта главнее любого чужого PlayerStart.
		if (bSettingsOverride && !bIsOurs) continue;
		// Чужой PlayerStart вне квартиры игнорируем: именно он уводил игрока наружу.
		if (!bIsOurs && !InsideApartment(Loc)) continue;

		StartLocation = Loc;
		StartRotation = It->GetActorRotation();
		bHasStart = true;
		break;
	}
	if (!bHasStart)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (APlayerStart* PS = W->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), StartLocation, StartRotation, Params))
		{
#if WITH_EDITOR
			PS->SetActorLabel(TEXT("KV_PlayerStart"));
#endif
			PS->Tags.Add(TEXT("KV_PlayerStart"));
		}
	}

	// Если пешка уже где-то в (0,0,0) — переносим её на старт сразу, не ждём таймер.
	if (APlayerController* PC = W->GetFirstPlayerController())
	{
		if (APawn* P = PC->GetPawn())
		{
			if (P->GetActorLocation().IsNearlyZero(1.f))
			{
				P->TeleportTo(StartLocation, StartRotation);
			}
		}
	}

	// 4) фигура
	bool bHasCreature = false;
	for (TActorIterator<AKvCreature> It(W); It; ++It) { bHasCreature = true; break; }
	if (!bHasCreature)
	{
		FActorSpawnParameters Params;
		Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		if (AKvCreature* Spawned = W->SpawnActor<AKvCreature>(
			AKvCreature::StaticClass(), FVector(100.f, 1560.f, 104.f),
			FRotator(0.f, 180.f, 0.f), Params))
		{
			UE_LOG(LogKvartira, Log, TEXT("фигура создана"));
		}
		else
		{
			// Молчаливый провал спавна — это игра без единого появления фигуры.
			// Лучше явно видеть в логе: тогда баг ищут в спавне, а не в сюжете.
			UE_LOG(LogKvartira, Warning, TEXT("фигура НЕ создана: SpawnActor вернул nullptr"));
		}
	}
}

void AKvGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);

	// ВАЖНО ПОРЯДОК: к моменту RestartPlayer() мир должен уже существовать,
	// иначе пешка родится в пустоте, а пол появится под ней через полсекунды.
	EnsurePlayableWorld();
}

AActor* AKvGameMode::ChoosePlayerStart_Implementation(AController* Player)
{
	// НИКАКОГО Super первым шагом. Раньше здесь стояло
	//     if (AActor* Found = Super::ChoosePlayerStart_Implementation(Player)) return Found;
	// и Super с радостью возвращал дефолтный PlayerStart, который движок
	// ставит в пустую карту в точке (0,0,0) — далеко за стенами квартиры.
	// Это и был баг «начинаю снаружи»: собственный старт в спальне
	// игнорировался, потому что Super успевал ответить первым.
	UWorld* W = GetWorld();
	if (!W) return nullptr;

	// 1) наш PlayerStart — по тегу, затем по имени (метка только в редакторе)
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		if (It->ActorHasTag(TEXT("KV_PlayerStart"))) return *It;
	}
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		if (It->GetActorNameOrLabel().Contains(TEXT("KV_PlayerStart"))) return *It;
	}

	// 2) PlayerStart, который реально лежит ВНУТРИ квартиры
	//    (между -300 и 700 по X, 0..1400 по Y, не выше потолка)
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		const FVector L = It->GetActorLocation();
		const bool bInside = L.X > -300.f && L.X < 700.f
			&& L.Y > 0.f && L.Y < 1400.f
			&& L.Z > -100.f && L.Z < 300.f;
		if (bInside) return *It;
	}

	// 3) Ничего подходящего: точка из настроек проекта.
	//    Всегда спавним — пустая карта иначе оставит игрока без пешки.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	return W->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), StartLocation, StartRotation, Params);
}

void AKvGameMode::BeginPlay()
{
	Super::BeginPlay();

	// повторно безопасно: функция идемпотентна
	EnsurePlayableWorld();

	// Сюжет стартует не по таймеру «на глаз», а когда есть живой игрок:
	// иначе StartStory() запоминает пустого персонажа и весь срез мёртв.
	UWorld* W = GetWorld();
	FTimerDelegate Poll;
	Poll.BindWeakLambda(this, [this, W]()
	{
		AKvPlayerController* PC = W ? Cast<AKvPlayerController>(W->GetFirstPlayerController()) : nullptr;
		AKvCharacter* Chr = PC ? Cast<AKvCharacter>(PC->GetPawn()) : nullptr;
		if (!Chr) return;   // ждём следующего тика таймера

		PC->PlacePawnAtStart(StartLocation, StartRotation);

		if (UKvStorySubsystem* Story = W->GetSubsystem<UKvStorySubsystem>())
		{
			Story->StartStory();
		}
		if (AKvHud* Hud = PC->GetKvHud())
		{
			Hud->ShowChapterCard(FText::FromString(TEXT("До полуночи")), 7.5f);
		}

		// ТИТР ПЕРВОЙ ГЛАВЫ ИДЁТ МИМО HandleChapterChanged.
		// Остальные главы ставятся через SetCurrentChapter -> делегат ->
		// HandleChapterChanged, и там же играет выдох под титром. А самый
		// первый титр GameMode показывает САМ — поэтому он оставался
		// единственным беззвучным, и звук, который я добавлял для титров,
		// на старте игры не срабатывал ни разу.
		// Только ПОСЛЕ проявления: титр идёт 7.5 с, но первые 0.9 с экран
		// чёрный (StartFadeHold), и выдох прозвучал бы в темноте — раньше,
		// чем игрок увидит хоть что-то. 1.0 с — титр уже на экране.
		W->GetTimerManager().ClearTimer(FirstChapterSfxHandle);
		W->GetTimerManager().SetTimer(FirstChapterSfxHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			UWorld* GW = GetWorld();
			if (!GW) return;
			if (UKvHorrorSubsystem* HS = GW->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->PlayChapterBreathe();
			}
		}), 1.0f, false);

		W->GetTimerManager().ClearTimer(StoryPollHandle);
	});
	if (W)
	{
		// 0.2 с — первый шанс, дальше повторяем, пока не появится пешка
		W->GetTimerManager().SetTimer(StoryPollHandle, Poll, 0.2f, true);
	}
}
