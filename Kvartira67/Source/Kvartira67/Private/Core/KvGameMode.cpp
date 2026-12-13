#include "Core/KvGameMode.h"
#include "Core/KvPlayerController.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"
#include "UI/KvHud.h"

#include "Engine/World.h"
#include "TimerManager.h"

AKvGameMode::AKvGameMode()
{
	DefaultPawnClass = AKvCharacter::StaticClass();
	PlayerControllerClass = AKvPlayerController::StaticClass();
	bStartPlayersAsSpectators = false;
}

void AKvGameMode::BeginPlay()
{
	Super::BeginPlay();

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
			if (AKvHud* Hud = PC->GetKvHud())
			{
				Hud->ShowChapterCard(FText::FromString(TEXT("До полуночи")), 7.5f);
			}
		}
	});
	GetWorldTimerManager().SetTimer(H, StartDelegate, 0.8f, false);
}
