#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "KvGameMode.generated.h"

/** Один игрок, без респавна: хоррор-прогулка по квартире. */
UCLASS()
class KVARTIRA67_API AKvGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	AKvGameMode();
	virtual void BeginPlay() override;
	/** Мир собирается ДО спавна игрока: иначе пешке некуда встать. */
	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	/** Если в карте нет PlayerStart — создаём его сами, а не оставляем игрока без пешки. */
	virtual AActor* ChoosePlayerStart_Implementation(AController* Player) override;

	/** Пустая карта? Тогда квартира и точка старта строятся кодом. */
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Boot") bool bAutoBuildApartment = true;
	UPROPERTY(EditDefaultsOnly, Category = "Kvartira|Boot") TSubclassOf<class AKvApartmentBuilder> BuilderClass;

protected:
	void EnsurePlayableWorld();

	FVector StartLocation = FVector(415.f, 1110.f, 95.f);
	FRotator StartRotation = FRotator(0.f, -90.f, 0.f);

	/** Ждём появления живой пешки, прежде чем запускать сюжет. */
	FTimerHandle StoryPollHandle;
	/** Выдох под титром первой главы: звучит, когда экран уже проявился. */
	FTimerHandle FirstChapterSfxHandle;
};
