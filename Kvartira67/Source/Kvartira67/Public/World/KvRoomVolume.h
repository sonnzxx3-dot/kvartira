#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KvRoomVolume.generated.h"

/**
 * Невидимый объём комнаты: по нему сюжет понимает, где игрок, а свет/туман подстраиваются под помещение.
 * Ставится один на комнату, размер — по габаритам помещения.
 */
UCLASS()
class KVARTIRA67_API AKvRoomVolume : public AActor
{
	GENERATED_BODY()

public:
	AKvRoomVolume();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Room")
	FName RoomId = TEXT("hall");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Room")
	FText DisplayName;

	/** Плотность тумана в этой комнате (для Exponential Height Fog через Blueprint-события). */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Room")
	float FogDensity = 0.02f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Room")
	float AmbientLux = 8.f;

	UPROPERTY(VisibleAnywhere, Category = "Kvartira|Room")
	class UBoxComponent* Bounds = nullptr;

	UFUNCTION(BlueprintPure, Category = "Kvartira|Room")
	bool ContainsPoint(const FVector& P) const;
};
