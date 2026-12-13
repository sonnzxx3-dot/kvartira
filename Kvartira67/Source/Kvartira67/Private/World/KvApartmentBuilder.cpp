#include "World/KvApartmentBuilder.h"
#include "World/KvDoorActor.h"
#include "World/KvFlickerLight.h"
#include "Interaction/KvInteractableActor.h"
#include "Horror/KvPeepholeActor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMeshActor.h"
#include "Components/PointLightComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "Kvartira67.h"
#include "World/KvProcMaterials.h"

namespace
{
	constexpr float K = 100.f; // метр в сантиметрах
}

AKvApartmentBuilder::AKvApartmentBuilder()
{
	PrimaryActorTick.bCanEverTick = false;

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SetRootComponent(Root);
}

void AKvApartmentBuilder::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);

	// в редакторе тоже строим — чтобы планировка была видна без Play
	BuildApartment();
}

void AKvApartmentBuilder::BeginPlay()
{
	Super::BeginPlay();

	if (!bBuilt) BuildApartment();
}

UStaticMesh* AKvApartmentBuilder::GetCubeMesh()
{
	static UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
	return Cube;
}

UMaterialInterface* AKvApartmentBuilder::LoadMaterialByName(const TCHAR* Name, UMaterialInterface* Fallback)
{
	if (Fallback) return Fallback;

	// сопоставляем имя материала с палитрой процедурных
	struct FMap { const TCHAR* Name; UKvProcMaterials::EPalette Pal; };
	static const FMap Map[] = {
		{ TEXT("M_Wall"),         UKvProcMaterials::EPalette::WallHall },
		{ TEXT("M_WallHall"),     UKvProcMaterials::EPalette::WallHall },
		{ TEXT("M_WallBedroom"),  UKvProcMaterials::EPalette::WallBedroom },
		{ TEXT("M_WallKitchen"),  UKvProcMaterials::EPalette::WallKitchen },
		{ TEXT("M_Floor"),        UKvProcMaterials::EPalette::Parlor },
		{ TEXT("M_Parquet"),      UKvProcMaterials::EPalette::Parlor },
		{ TEXT("M_Ceiling"),      UKvProcMaterials::EPalette::Ceiling },
		{ TEXT("M_Concrete"),     UKvProcMaterials::EPalette::Concrete },
		{ TEXT("M_Door"),         UKvProcMaterials::EPalette::Door },
		{ TEXT("M_DoorEntrance"), UKvProcMaterials::EPalette::DoorEntrance },
	};

	for (const FMap& M : Map)
	{
		if (FString(Name) == M.Name)
		{
			return UKvProcMaterials::Get(M.Pal);
		}
	}
	return nullptr;
}


AActor* AKvApartmentBuilder::Box(const FString& Name, const FVector& CenterM, const FVector& SizeM, UMaterialInterface* Mat)
{
	UStaticMesh* Cube = GetCubeMesh();
	if (!Cube || !GetWorld()) return nullptr;

	AStaticMeshActor* A = GetWorld()->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), FTransform::Identity);
	if (!A) return nullptr;

	// Прикрепляем до трансформа, иначе масштаб родителя умножит наш.
	A->AttachToActor(this, FAttachmentTransformRules::KeepRelativeTransform);

	UStaticMeshComponent* C = A->GetStaticMeshComponent();
	C->SetStaticMesh(Cube);
	C->SetMobility(EComponentMobility::Static);
	C->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
	C->SetCollisionProfileName(TEXT("BlockAll"));
	C->SetCastShadow(true);
	if (Mat) C->SetMaterial(0, Mat);

#if WITH_EDITOR
	A->SetActorLabel(Name);
#endif
	// Engine Cube — 100 uu. Масштаб = размер, центр = позиция.
	A->SetActorRelativeLocation(CenterM * K);
	A->SetActorRelativeScale3D(SizeM);
	return A;
}

void AKvApartmentBuilder::Wall(const FString& Name, float X1, float Y1, float X2, float Y2, float Height, float Thickness)
{
	const bool bHoriz = FMath::Abs(X2 - X1) >= FMath::Abs(Y2 - Y1);
	const float T = FMath::Max(Thickness, 0.08f);
	const float SX = bHoriz ? FMath::Abs(X2 - X1) : T;   // длина или толщина, метры
	const float SY = bHoriz ? T : FMath::Abs(Y2 - Y1);
	Box(Name, FVector((X1 + X2) * 0.5f, (Y1 + Y2) * 0.5f, Height * 0.5f),
		FVector(SX, SY, Height), LoadMaterialByName(TEXT("M_Wall"), WallMaterial));
}

void AKvApartmentBuilder::Slab(const FString& Name, float X1, float Y1, float X2, float Y2, float Z, bool bCeiling, UMaterialInterface* Override)
{
	const FVector Center((X1 + X2) * 0.5f, (Y1 + Y2) * 0.5f, Z);
	const FVector Size(FMath::Abs(X2 - X1), FMath::Abs(Y2 - Y1), 0.1f);
	UMaterialInterface* Mat = Override;
	if (!Mat)
	{
		Mat = bCeiling
			? LoadMaterialByName(TEXT("M_Ceiling"), CeilingMaterial)
			: LoadMaterialByName(TEXT("M_Floor"), FloorMaterial);
	}
	Box(Name, Center, Size, Mat);
}

AKvFlickerLight* AKvApartmentBuilder::Lamp(const FString& Name, const FVector& LocM, float Intensity, float Radius, float Temp, bool bFlicker, bool bDropouts)
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;

	AKvFlickerLight* L = W->SpawnActor<AKvFlickerLight>(AKvFlickerLight::StaticClass(), LocM * K, FRotator::ZeroRotator);
	if (!L) return nullptr;
	L->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);

#if WITH_EDITOR
	L->SetActorLabel(Name);
#endif
	L->BaseIntensity = Intensity;
	L->FlickerAmount = bFlicker ? 0.22f : 0.f;
	L->bHasDropouts = bDropouts;
	L->Light->SetIntensity(Intensity);
	L->Light->SetAttenuationRadius(Radius);
	L->Light->SetTemperature(Temp);
	return L;
}

AKvDoorActor* AKvApartmentBuilder::Door(const FString& Name, const FVector& LocM, float Yaw, FName Tag, bool bLocked)
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;

	AKvDoorActor* D = W->SpawnActor<AKvDoorActor>(AKvDoorActor::StaticClass(), LocM * K, FRotator(0.f, Yaw, 0.f));
	if (!D) return nullptr;
	D->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);

#if WITH_EDITOR
	D->SetActorLabel(Name);
#endif
	D->StoryTag = Tag;
	D->bLocked = bLocked;
	if (D->Leaf)
	{
		UMaterialInterface* Mat = LoadMaterialByName(bLocked ? TEXT("M_DoorEntrance") : TEXT("M_Door"),
			bLocked ? EntranceDoorMaterial : DoorMaterial);
		if (UStaticMesh* Cube = GetCubeMesh())
		{
			D->Leaf->SetStaticMesh(Cube);
			// петля у косяка: полотно уходит вбок на половину ширины и вниз на половину высоты
			D->Leaf->SetRelativeLocation(FVector(0.f, 43.f, 101.f));
			D->Leaf->SetRelativeScale3D(FVector(0.06f, 0.86f, 2.02f));
			if (Mat) D->Leaf->SetMaterial(0, Mat);
		}
	}
	return D;
}

AKvInteractableActor* AKvApartmentBuilder::Prop(const FString& Name, const FVector& LocM, FName Tag, const FString& Prompt)
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;

	AKvInteractableActor* P = W->SpawnActor<AKvInteractableActor>(AKvInteractableActor::StaticClass(), LocM * K, FRotator::ZeroRotator);
	if (!P) return nullptr;
	P->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);

#if WITH_EDITOR
	P->SetActorLabel(Name);
#endif
	P->StoryTag = Tag;
	P->PromptText = FText::FromString(Prompt);
	if (UStaticMesh* Cube = GetCubeMesh())
	{
		// 6 x 22 x 22 см: часы, выключатель, записка — мелкий предмет на стене
		P->Mesh->SetStaticMesh(Cube);
		P->Mesh->SetRelativeScale3D(FVector(0.06f, 0.22f, 0.22f));
		UMaterialInterface* Mat = UKvProcMaterials::Get(UKvProcMaterials::EPalette::Door);
		if (Mat) P->Mesh->SetMaterial(0, Mat);
	}
	return P;
}

AKvPeepholeActor* AKvApartmentBuilder::Peephole(const FVector& LocM, float Yaw)
{
	UWorld* W = GetWorld();
	if (!W) return nullptr;

	AKvPeepholeActor* P = W->SpawnActor<AKvPeepholeActor>(AKvPeepholeActor::StaticClass(), LocM * K, FRotator(0.f, Yaw, 0.f));
	if (P)
	{
#if WITH_EDITOR
		P->SetActorLabel(TEXT("KV_Peephole"));
#endif
		P->StoryTag = TEXT("peephole");
		P->EyeYaw = Yaw;
		P->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	}
	return P;
}

void AKvApartmentBuilder::BuildApartment()
{
	if (bBuilt || !GetWorld()) return;
	bBuilt = true;

	// ---------- полы и потолки
	struct FRoom { const TCHAR* Name; float X1, Y1, X2, Y2; };
	const FRoom Rooms[] = {
		{ TEXT("Living"),  0.f, 0.f, 5.f, 4.5f },
		{ TEXT("Hall"),    0.f, 4.5f, 2.f, 13.5f },
		{ TEXT("Kitchen"), 2.f, 4.5f, 6.f, 9.5f },
		{ TEXT("Bedroom"), 2.f, 9.5f, 6.2f, 13.5f },
		{ TEXT("Bath"),   -2.6f, 6.f, 0.f, 9.6f },
		{ TEXT("Storage"),-2.6f, 9.6f, 0.f, 12.6f },
	};
	for (const FRoom& R : Rooms)
	{
		const FString RoomName(R.Name);
		UMaterialInterface* FloorMat = nullptr;
		if (RoomName == TEXT("Kitchen"))      FloorMat = UKvProcMaterials::Get(UKvProcMaterials::EPalette::Linoleum);
		else if (RoomName == TEXT("Bath"))    FloorMat = UKvProcMaterials::Get(UKvProcMaterials::EPalette::Tile);
		else if (RoomName == TEXT("Storage")) FloorMat = UKvProcMaterials::Get(UKvProcMaterials::EPalette::Concrete);
		else                                  FloorMat = UKvProcMaterials::Get(UKvProcMaterials::EPalette::Parlor);

		Slab(FString::Printf(TEXT("Floor_%s"), R.Name), R.X1, R.Y1, R.X2, R.Y2, -0.05f, false, FloorMat);
		Slab(FString::Printf(TEXT("Ceil_%s"), R.Name), R.X1, R.Y1, R.X2, R.Y2, 2.85f, true);
	}
	Slab(TEXT("Floor_Stair"), -1.5f, 13.5f, 3.5f, 18.f, -0.23f, false, UKvProcMaterials::Get(UKvProcMaterials::EPalette::Concrete));
	Slab(TEXT("Ceil_Stair"), -1.5f, 13.5f, 3.5f, 18.f, 5.25f, true);

	// ---------- стены: те же проёмы, что в веб-срезе
	int32 W = 0;
	auto WallN = [this, &W](float X1, float Y1, float X2, float Y2, float H = 2.8f)
	{
		Wall(FString::Printf(TEXT("W_%02d"), W++), X1, Y1, X2, Y2, H);
	};

	// зал
	WallN(0.f, 0.f, 5.f, 0.f); WallN(0.f, 0.f, 0.f, 1.3f); WallN(0.f, 3.1f, 0.f, 4.5f);
	WallN(0.f, 4.5f, 0.55f, 4.5f); WallN(1.45f, 4.5f, 2.f, 4.5f); WallN(2.f, 4.5f, 5.f, 4.5f);
	WallN(5.f, 0.f, 5.f, 4.5f);
	// коридор
	WallN(0.f, 4.5f, 0.f, 6.f); WallN(0.f, 7.3f, 0.f, 8.1f); WallN(0.f, 9.6f, 0.f, 10.4f); WallN(0.f, 11.2f, 0.f, 13.5f);
	WallN(2.f, 5.2f, 2.f, 6.f); WallN(2.f, 6.f, 2.f, 10.6f); WallN(2.f, 11.4f, 2.f, 13.5f);
	WallN(0.f, 13.5f, 0.45f, 13.5f); WallN(1.35f, 13.5f, 2.f, 13.5f);
	// кухня
	WallN(6.f, 4.5f, 6.f, 6.4f); WallN(6.f, 8.6f, 6.f, 9.5f); WallN(2.f, 9.5f, 6.f, 9.5f);
	// спальня
	WallN(6.2f, 9.5f, 6.2f, 11.0f); WallN(6.2f, 12.4f, 6.2f, 13.5f); WallN(2.f, 13.5f, 6.2f, 13.5f);
	// ванная и кладовка
	WallN(-2.6f, 6.f, 0.f, 6.f); WallN(-2.6f, 9.6f, 0.f, 9.6f);
	WallN(-2.6f, 6.f, -2.6f, 9.6f); WallN(-2.6f, 9.6f, -2.6f, 12.6f); WallN(-2.6f, 12.6f, 0.f, 12.6f);
	// лестничная клетка: две полные высоты
	WallN(-1.5f, 13.5f, -1.5f, 18.f, 5.2f);
	WallN(3.5f, 13.5f, 3.5f, 18.f, 5.2f);
	WallN(-1.5f, 18.f, 3.5f, 18.f, 5.2f);

	// ступени вверх — для силуэта в глазке
	for (int32 i = 0; i < 7; ++i)
	{
		Box(FString::Printf(TEXT("Step_%d"), i), FVector(2.75f, 17.4f - i * 0.32f, 1.0f + i * 0.18f),
			FVector(1.4f, 0.3f, 0.18f), LoadMaterialByName(TEXT("M_Concrete"), WallMaterial));
	}

	// ---------- свет
	Lamp(TEXT("Lamp_Hall_Mid"),   FVector(1.0f, 9.0f, 2.5f),   95.f, 6.5f, 2700.f, true,  false);
	Lamp(TEXT("Lamp_Hall_Far"),   FVector(1.0f, 12.6f, 2.5f),  75.f, 6.0f, 2700.f, true,  false);
	Lamp(TEXT("Lamp_Kitchen"),    FVector(4.4f, 7.2f, 2.35f),  85.f, 7.0f, 2900.f, true,  false);
	Lamp(TEXT("Lamp_Bedroom"),    FVector(4.1f, 11.8f, 2.45f), 80.f, 7.0f, 2800.f, false, false);
	Lamp(TEXT("Lamp_Nightstand"), FVector(5.9f, 12.3f, 0.95f), 28.f, 3.4f, 2300.f, false, false);
	Lamp(TEXT("Lamp_Living"),     FVector(4.55f, 3.65f, 1.85f),70.f, 6.5f, 2700.f, false, false);
	Lamp(TEXT("Lamp_Stair"),      FVector(1.0f, 15.4f, 2.1f),  150.f, 9.0f, 3000.f, false, true);
	Lamp(TEXT("Moon_Bedroom"),    FVector(2.0f, 13.7f, 1.9f),  45.f, 6.0f, 8200.f, false, false);
	Lamp(TEXT("Moon_Kitchen"),    FVector(5.6f, 7.5f, 1.9f),   38.f, 6.0f, 8200.f, false, false);

	// ---------- интерактив
	Prop(TEXT("KV_Clock"),  FVector(5.55f, 7.9f, 1.8f),   TEXT("clock_kitchen"), TEXT("Посмотреть на часы"));
	Prop(TEXT("KV_Mirror"), FVector(6.05f, 11.5f, 1.5f),  TEXT("mirror_bed"),    TEXT("Посмотреть в зеркало"));
	Prop(TEXT("KV_Note"),   FVector(5.98f, 11.5f, 1.47f), TEXT("note"),          TEXT("Прочитать записку"));
	Prop(TEXT("KV_Switch"), FVector(2.14f, 12.3f, 1.3f),  TEXT("switch"),        TEXT("Выключатель"));

	Door(TEXT("KV_Door_Living"),   FVector(0.55f, 4.5f, 1.02f),   0.f, TEXT("door_living"),   false);
	Door(TEXT("KV_Door_Bedroom"),  FVector(2.0f, 10.6f, 1.02f),   0.f, TEXT("door_bedroom"),  false);
	Door(TEXT("KV_Door_Entrance"), FVector(0.9f, 13.5f, 1.02f),   0.f, TEXT("door_entrance"), true);

	Peephole(FVector(0.9f, 13.56f, 1.5f), 90.f);

	UE_LOG(LogKvartira, Log, TEXT("квартира построена: %d стен, свет, интерактив"), W);
}
