#include "Core/KvGameMode.h"
#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
#include "UI/KvHud.h"
#include "World/KvApartmentBuilder.h"
#include "World/KvRoomVolume.h"
#include "World/KvAtmosphere.h"
#include "Horror/KvCreature.h"

#include "Engine/World.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"

AKvGameMode::AKvGameMode()
{
	DefaultPawnClass = AKvCharacter::StaticClass();
	PlayerControllerClass = AKvPlayerController::StaticClass();
	bStartPlayersAsSpectators = false;
	BuilderClass = AKvApartmentBuilder::StaticClass();
}

void AKvGameMode::EnsurePlayableWorld()
{
	UWorld* W = GetWorld();
	if (!W || !bAutoBuildApartment) return;

	// 1) квартира: если на карте нет ни одного билдера — строим
	bool bHasBuilder = false;
	for (TActorIterator<AKvApartmentBuilder> It(W); It; ++It) { bHasBuilder = true; break; }
	if (!bHasBuilder)
	{
		W->SpawnActor<AKvApartmentBuilder>(BuilderClass ? BuilderClass : AKvApartmentBuilder::StaticClass(), FTransform::Identity);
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

	// 3) PlayerStart: ставим всегда и в известное место — пешка родится там.
	//    (В пустой карте без PlayerStart движок не спавнит игрока.)
	StartLocation = FVector(415.f, 1110.f, 95.f);
	StartRotation = FRotator(0.f, -90.f, 0.f);

	// если PlayerStart уже стоял в карте — уважаем его позицию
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
		W->SpawnActor<APlayerStart>(APlayerStart::StaticClass(), StartLocation, StartRotation);
	}

	// 4) фигура
	bool bHasCreature = false;
	for (TActorIterator<AKvCreature> It(W); It; ++It) { bHasCreature = true; break; }
	if (!bHasCreature)
	{
		W->SpawnActor<AKvCreature>(AKvCreature::StaticClass(), FVector(102.f, 1520.f, 0.f), FRotator(0.f, 180.f, 0.f));
	}
}

void AKvGameMode::BeginPlay()
{
	Super::BeginPlay();

	EnsurePlayableWorld();

	// сюжет стартует, когда мир уже собрался (карта, свет, HUD)
	FTimerHandle H;
	FTimerDelegate StartDelegate = FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
		{
			Story->StartStory();
		}
		if (AKvPlayerController* PC = Cast<AKvPlayerController>(GetWorld()->GetFirstPlayerController()))
		{
			PC->PlacePawnAtStart(StartLocation, StartRotation);
			if (AKvHud* Hud = PC->GetKvHud())
			{
				Hud->ShowChapterCard(FText::FromString(TEXT("До полуночи")), 7.5f);
			}
		}
	});
	GetWorldTimerManager().SetTimer(H, StartDelegate, 0.8f, false);
}
