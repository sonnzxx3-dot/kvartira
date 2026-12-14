#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "KvSubtleMotion.generated.h"

/**
 * Едва заметное движение реквизита — то, что отделяет живую комнату
 * от макета.
 *
 * Зачем отдельный актор: шторы в квартире — это два статичных куба
 * (KitchenCurtain, BedroomCurtain), которые не двигались вообще. В
 * комнате, где всё стоит как влитое, глаз моментально понимает, что
 * перед ним декорация. Достаточно 1–2 сантиметров хода, чтобы
 * пространство стало «дышать»: это самый дешёвый по стоимости кадра
 * и самый заметный по ощущению приём в этом жанре.
 *
 * Всё сделано через SetActorRotation/SetActorScale3D у прикреплённых
 * компонентов — никаких анимационных ассетов и кривых не нужно.
 */
UCLASS(Blueprintable)
class KVARTIRA67_API AKvSubtleMotion : public AActor
{
	GENERATED_BODY()

public:
	AKvSubtleMotion();

	virtual void BeginPlay() override;
	virtual void Tick(float DeltaSeconds) override;

	/**
	 * Наклон вбок, градусы. Штора качается, лампа чуть покачивается,
	 * а пламя свечи «пляшет» именно этим.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	float SwayDegrees = 1.2f;

	/** Покачивание по второй оси — чтобы движение не было плоским. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	float SwayDegreesPitch = 0.4f;

	/** Скорость, Гц. 0.25 — медленно, как сквозняк; 2.0 — как дрожь. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	float Frequency = 0.27f;

	/** Разброс фазы, чтобы рядом стоящие предметы не качались синхронно. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	float PhaseOffset = 0.f;

	/** Необязательное «дыхание» размера: 0 — выключено. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	float PulseScale = 0.f;

	/** Если задан — покачивание только пока true. Для шторы у открытого окна. */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	bool bActive = true;

	/**
	 * НАСКОЛЬКО СТРАХ РАЗГОНЯЕТ КАЧАНИЕ.
	 * Раньше шторы ходили с одной амплитудой всю игру — и в тихой
	 * спальне на старте, и в финале, когда дом уже «не тот». Комната,
	 * которая дышит одинаково при страхе 0.12 и при 1.0, перестаёт
	 * быть участником: это просто декорация с моторчиком.
	 * Множитель = Lerp(1, 1 + SwayFearGain, Fear): на старте шторы
	 * еле живы, к финалу их заметно тянет.
	 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Kvartira|Motion")
	float SwayFearGain = 0.7f;

private:
	float Phase = 0.f;
	FRotator BaseRotation;
	FVector BaseScale = FVector::OneVector;
};
