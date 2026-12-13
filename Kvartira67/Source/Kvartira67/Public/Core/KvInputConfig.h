#pragma once

#include "CoreMinimal.h"
#include "Engine/DeveloperSettings.h"
#include "KvInputConfig.generated.h"

class UInputMappingContext;
class UInputAction;

/**
 * Input-ассеты живут как Content-ассеты, но для того, чтобы проект запускался
 * «из коробки» даже без них, код умеет собрать IMC/IA на лету.
 *
 * Как только в Content/Input появятся IMC_Default и IA_*, Blueprint-гейммод
 * подставит их в AKvCharacter — и ручное создание больше не нужно.
 */
UCLASS(Config = Game, DefaultConfig, meta = (DisplayName = "Квартира 67"))
class KVARTIRA67_API UKvInputConfig : public UDeveloperSettings
{
	GENERATED_BODY()

public:
	/** Собранный на лету контекст, если Content/Input ещё пуст. */
	static UInputMappingContext* LoadDefaultMapping();
	static UInputAction* GetAction(FName ActionName);

	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputMappingContext> DefaultMapping;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Move;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Look;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Interact;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Journal;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Mute;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Pause;
	UPROPERTY(Config, EditAnywhere, Category = "Input") TSoftObjectPtr<UInputAction> Sprint;

	/** Имена, под которыми лежат собранные в рантайме ассеты. */
	static const FName MoveActionName;
	static const FName LookActionName;
	static const FName InteractActionName;
	static const FName JournalActionName;
	static const FName MuteActionName;
	static const FName PauseActionName;
	static const FName SprintActionName;
};
