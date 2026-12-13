#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KvApartmentBuilder.generated.h"

class UStaticMesh;
class UMaterialInterface;
class USceneComponent;
class AKvDoorActor;
class AKvInteractableActor;
class AKvPeepholeActor;
class AKvFlickerLight;

/**
 * Собирает квартиру прямо в рантайме: стены, полы, потолки, свет и интерактив.
 * Одна точка правды о планировке — этот класс. Если в Content/Materials найдутся
 * материалы с нужными именами, они подставятся сами; иначе всё рисуется дефолтным
 * материалом движка, и уровень всё равно читается.
 *
 * Ставится в пустую карту (или спавнится гейммодом) — и квартира есть.
 */
UCLASS()
class KVARTIRA67_API AKvApartmentBuilder : public AActor
{
	GENERATED_BODY()

public:
	AKvApartmentBuilder();

	virtual void OnConstruction(const FTransform& Transform) override;
	virtual void BeginPlay() override;

	UFUNCTION(BlueprintCallable) void BuildApartment();

	/** Материалы-заглушки можно переопределить в редакторе. */
	UPROPERTY(EditAnywhere, Category = "Kvartira|Materials") UMaterialInterface* WallMaterial = nullptr;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Materials") UMaterialInterface* FloorMaterial = nullptr;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Materials") UMaterialInterface* CeilingMaterial = nullptr;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Materials") UMaterialInterface* DoorMaterial = nullptr;
	UPROPERTY(EditAnywhere, Category = "Kvartira|Materials") UMaterialInterface* EntranceDoorMaterial = nullptr;

	UPROPERTY(EditAnywhere, Category = "Kvartira|Build") bool bSpawnGameplayActors = true;

protected:
	USceneComponent* Root = nullptr;

	UStaticMesh* GetCubeMesh();
	UMaterialInterface* LoadMaterialByName(const TCHAR* Name, UMaterialInterface* Fallback);

	AActor* Box(const FString& Name, const FVector& CenterM, const FVector& SizeM, UMaterialInterface* Mat);

	/**
	 * Придаёт готовому объекту еле заметное движение (шторы, пламя, пар).
	 * Врагает AKvSubtleMotion и прикрепляет к нему цель, чтобы не
	 * пересчитывать трансформы вручную. Phase сдвигает качание — два
	 * предмета рядом не должны двигаться в такт.
	 */
	void Sway(AActor* Target, float Degrees, float Frequency, float Phase);
	void Wall(const FString& Name, float X1, float Y1, float X2, float Y2, float Height = 2.8f, float Thickness = 0.16f);
	void Slab(const FString& Name, float X1, float Y1, float X2, float Y2, float Z, bool bCeiling, UMaterialInterface* Override = nullptr);

	AKvFlickerLight* Lamp(const FString& Name, const FVector& LocM, float Intensity, float Radius, float Temp, bool bFlicker, bool bDropouts);
	AKvDoorActor* Door(const FString& Name, const FVector& LocM, float Yaw, FName Tag, bool bLocked);
	AKvInteractableActor* Prop(const FString& Name, const FVector& LocM, FName Tag, const FString& Prompt);
	AKvPeepholeActor* Peephole(const FVector& LocM, float Yaw);

	bool bBuilt = false;
};
