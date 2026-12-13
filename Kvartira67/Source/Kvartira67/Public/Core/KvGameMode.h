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
};
