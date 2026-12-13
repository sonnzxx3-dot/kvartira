#include "World/KvRoomVolume.h"
#include "Components/BoxComponent.h"

AKvRoomVolume::AKvRoomVolume()
{
	PrimaryActorTick.bCanEverTick = false;

	Bounds = CreateDefaultSubobject<UBoxComponent>(TEXT("Bounds"));
	SetRootComponent(Bounds);
	Bounds->SetBoxExtent(FVector(200.f, 200.f, 140.f));
	Bounds->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Bounds->SetGenerateOverlapEvents(false);
	Bounds->ShapeColor = FColor(140, 200, 180);
}

bool AKvRoomVolume::ContainsPoint(const FVector& P) const
{
	if (!Bounds) return false;

	// ВАЖНО: Scaled, а не Unscaled. С Unscaled экстентом объём, у которого
	// на акторе стоит scale, проверял бы не ту область — и комната
	// «не узнавалась» бы при любом отличии масштаба от единицы. Сейчас
	// билдер спавнит их с scale 1, но это не гарантия на будущее.
	const FVector Local = Bounds->GetComponentTransform().InverseTransformPosition(P);
	const FVector Ext = Bounds->GetScaledBoxExtent();
	return FMath::Abs(Local.X) <= Ext.X && FMath::Abs(Local.Y) <= Ext.Y && FMath::Abs(Local.Z) <= Ext.Z;
}
