#include "Core/KvGameMode.h"
#include "Kvartira67.h"
#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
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

	// Project Settings → Game → «Квартира 67» может переопределить точку старта.
	if (Settings && !Settings->PlayerStartLocation.IsNearlyZero())
	{
		StartLocation = Settings->PlayerStartLocation;
		StartRotation = Settings->PlayerStartRotation;
	}

	bool bHasStart = false;
	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		StartLocation = It->GetActorLocation();
		StartRotation = It->GetActorRotation();
		bHasStart = true;
		break;
	}
	if (!bHasStart)
	{
		if (APlayerStart* PS = W->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), StartLocation, StartRotation))
		{
#if WITH_EDITOR
			PS->SetActorLabel(TEXT("KV_PlayerStart"));
#endif
			(void)PS;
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
		W->SpawnActor<AKvCreature>(AKvCreature::StaticClass(), FVector(100.f, 1560.f, 104.f), FRotator(0.f, 180.f, 0.f));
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
	if (AActor* Found = Super::ChoosePlayerStart_Implementation(Player))
	{
		return Found;
	}

	// Пустая карта без PlayerStart: создаём точку старта здесь, иначе игрок
	// останется без пешки и увидит пустоту с надписью «Spectating».
	UWorld* W = GetWorld();
	if (!W) return nullptr;

	for (TActorIterator<APlayerStart> It(W); It; ++It)
	{
		return *It;
	}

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

		W->GetTimerManager().ClearTimer(StoryPollHandle);
	});
	if (W)
	{
		// 0.2 с — первый шанс, дальше повторяем, пока не появится пешка
		W->GetTimerManager().SetTimer(StoryPollHandle, Poll, 0.2f, true);
	}
}
