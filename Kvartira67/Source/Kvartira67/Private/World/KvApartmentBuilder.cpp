#include "World/KvApartmentBuilder.h"
#include "World/KvDoorActor.h"
#include "World/KvFlickerLight.h"
#include "Interaction/KvInteractableActor.h"
#include "Horror/KvPeepholeActor.h"
#include "World/KvSubtleMotion.h"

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
	// Здесь НЕ строим: OnConstruction вызывается внутри SpawnActor, и вложенный
	// SpawnActor (стены, лампы) на этом этапе даёт пропущенные или пустые акторы.
	// Квартиру собирает BeginPlay / явный вызов из гейммода.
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

	// Сначала — настоящий ассет из проекта. README обещает, что материалы
	// кладутся в Content/Materials и билдер их подхватит, но эта функция
	// их даже не искала: сразу отдавала процедурную палитру. Теперь ищет,
	// с кэшем, чтобы не дёргать LoadObject на каждый куб геометрии.
	if (Name)
	{
		static TMap<FString, UMaterialInterface*> Cache;
		const FString Key(Name);
		if (UMaterialInterface** Hit = Cache.Find(Key))
		{
			// Ключ есть: либо ассет, либо заведомый промах (nullptr).
			// В обоих случаях LoadObject больше не нужен — идём в палитру.
			if (*Hit) return *Hit;
		}
		else
		{
			const FString Path = FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name);
			UMaterialInterface* Loaded = LoadObject<UMaterialInterface>(nullptr, *Path);
			// Ассеты из /Game/ надо держать в корне GC: статическая TMap
			// для сборщика мусора не существует, и загруженный материал
			// мог быть выгружен вместе с пакетом, оставив в кэше висячий
			// указатель. Промах (nullptr) запоминаем как есть.
			if (Loaded) Loaded->AddToRoot();
			Cache.Add(Key, Loaded);
			if (Loaded) return Loaded;
		}
	}

	// сопоставляем имя материала с палитрой процедурных
	struct FMap { const TCHAR* Name; EKvPalette Pal; };
	static const FMap Map[] = {
		{ TEXT("M_Wall"),         EKvPalette::WallHall },
		{ TEXT("M_WallHall"),     EKvPalette::WallHall },
		{ TEXT("M_WallBedroom"),  EKvPalette::WallBedroom },
		{ TEXT("M_WallKitchen"),  EKvPalette::WallKitchen },
		{ TEXT("M_Floor"),        EKvPalette::Parlor },
		{ TEXT("M_Parquet"),      EKvPalette::Parlor },
		{ TEXT("M_Ceiling"),      EKvPalette::Ceiling },
		{ TEXT("M_Concrete"),     EKvPalette::Concrete },
		{ TEXT("M_Door"),         EKvPalette::Door },
		{ TEXT("M_DoorEntrance"), EKvPalette::DoorEntrance },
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
	// Мир строится в рантайме: статичный компонент, появившийся после старта,
	// в большинстве сборок просто не отрисуется. Только Movable.
	C->SetMobility(EComponentMobility::Movable);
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

void AKvApartmentBuilder::Sway(AActor* Target, float Degrees, float Frequency, float Phase)
{
	if (!Target || !GetWorld()) return;

	// Движение живёт на ОТДЕЛЬНОМ акторе, а не на самом предмете: у шторы
	// трансформ задан билдером, и покачивать его напрямую — значит каждый
	// кадр вычитать базу заново. Пусть базу держит AKvSubtleMotion, а штора
	// висит на нём как ребёнок.
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AKvSubtleMotion* M = GetWorld()->SpawnActor<AKvSubtleMotion>(
		AKvSubtleMotion::StaticClass(), Target->GetActorLocation(), Target->GetActorRotation(), Params);
	if (!M) return;

	M->SwayDegrees = Degrees;
	M->Frequency = Frequency;
	M->PhaseOffset = Phase;
	// Пульсация размера у шторы — 0, ткань не растягивается.
	M->PulseScale = 0.f;

	// Прикрепляем ровно в мировой трансформ, чтобы не сдвинуть штору.
	M->AttachToActor(this, FAttachmentTransformRules::KeepWorldTransform);
	Target->AttachToActor(M, FAttachmentTransformRules::KeepWorldTransform);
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
	const FVector SlabSize(FMath::Abs(X2 - X1), FMath::Abs(Y2 - Y1), 0.1f);
	UMaterialInterface* Mat = Override;
	if (!Mat)
	{
		Mat = bCeiling
			? LoadMaterialByName(TEXT("M_Ceiling"), CeilingMaterial)
			: LoadMaterialByName(TEXT("M_Floor"), FloorMaterial);
	}
	Box(Name, Center, SlabSize, Mat);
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
	// Radius приходит в метрах — в движке это сантиметры, иначе свет живёт в 6 см
	L->Light->SetAttenuationRadius(Radius * K);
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
	// Дверь спальни — та, которую игрок ЗАХЛОПЫВАЕТ по сюжету перед зеркалом.
	// Раньше bSlam никто не выставлял, флаг был мёртвым, и все двери звучали
	// одинаковым тихим скрипом. Входная дверь заперта, ей хлопок не нужен.
	D->bSlam = (Tag == TEXT("door_bedroom"));
	if (D->Leaf)
	{
		UMaterialInterface* Mat = LoadMaterialByName(bLocked ? TEXT("M_DoorEntrance") : TEXT("M_Door"),
			bLocked ? EntranceDoorMaterial : DoorMaterial);
		if (UStaticMesh* Cube = GetCubeMesh())
		{
			D->Leaf->SetStaticMesh(Cube);
			// петля у косяка: полотно уходит вбок на половину ширины и вниз на половину высоты
			// Hinge висит на высоте петли (1.97 м). Полотно — 86×202 см от пола:
			// вниз на половину высоты минус 5 см зазора, вбок на половину ширины.
			D->Leaf->SetRelativeLocation(FVector(0.f, 43.f, -101.f));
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

	// Зеркало — крупное: 6 x 60 x 90 см. Раньше ВСЕ пропсы (и зеркало, и часы,
	// и выключатель) получали один куб 6x22x22 с материалом двери. Зеркало
	// выглядело как деревянный кружок на стене — игрок не понимал, что это
	// зеркало, и не смотрел в него.
	// У каждого предмета свой силуэт. Раньше ВСЕ пропсы были одним кубом
	// 6x22x22 с материалом двери: на кухне часы не отличались от выключателя,
	// а выключатель — от куска плинтуса.
	const FString TagStr = Tag.ToString();
	const bool bIsMirror = TagStr.StartsWith(TEXT("mirror"));
	const bool bIsClock  = TagStr.StartsWith(TEXT("clock"));

	FVector Size(0.06f, 0.22f, 0.22f);            // выключатель и прочее мелкое
	EKvPalette Pal = EKvPalette::Door;
	if (bIsMirror)      { Size = FVector(0.06f, 0.60f, 0.90f); Pal = EKvPalette::Mirror; }
	else if (bIsClock)  { Size = FVector(0.10f, 0.38f, 0.38f); Pal = EKvPalette::Ceiling; }

	if (UStaticMesh* Cube = GetCubeMesh())
	{
		P->Mesh->SetStaticMesh(Cube);
		P->Mesh->SetRelativeScale3D(Size);
		UMaterialInterface* Mat = UKvProcMaterials::Get(Pal);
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
		if (RoomName == TEXT("Kitchen"))      FloorMat = UKvProcMaterials::Get(EKvPalette::Linoleum);
		else if (RoomName == TEXT("Bath"))    FloorMat = UKvProcMaterials::Get(EKvPalette::Tile);
		else if (RoomName == TEXT("Storage")) FloorMat = UKvProcMaterials::Get(EKvPalette::Concrete);
		else                                  FloorMat = UKvProcMaterials::Get(EKvPalette::Parlor);

		Slab(FString::Printf(TEXT("Floor_%s"), R.Name), R.X1, R.Y1, R.X2, R.Y2, -0.05f, false, FloorMat);
		Slab(FString::Printf(TEXT("Ceil_%s"), R.Name), R.X1, R.Y1, R.X2, R.Y2, 2.85f, true);
	}
	Slab(TEXT("Floor_Stair"), -1.5f, 13.5f, 3.5f, 18.f, -0.23f, false, UKvProcMaterials::Get(EKvPalette::Concrete));
	Slab(TEXT("Ceil_Stair"), -1.5f, 13.5f, 3.5f, 18.f, 5.25f, true);

	// ---------- плита-подложка: страховка от «дырок» между полами и провалов
	// в пустой карте. 20 см бетона под всей планировкой.
	// Верх подложки — ТОЛЬКО под самым низким полом (лестница, -0.28).
	// Раньше она стояла верхом на -0.25, а пол комнат кончается на -0.10:
	// между ними оставалась щель 15 см. Поднять её до -0.10 нельзя —
	// тогда она на 8 см выступает НАД полом лестницы (-0.18) и игрок
	// на лестнице упирается в бетон. Поэтому тянем её вниз: -1.13..-0.28,
	// ровно до низа лестничного пола, и щели нет нигде.
	Box(TEXT("Subfloor"), FVector(2.0f, 9.0f, -0.705f), FVector(12.6f, 19.4f, 0.85f),
		UKvProcMaterials::Get(EKvPalette::Concrete));

	// ---------- перемычки над проёмами (2.02..2.80 м): без них дверь — это проём
	// от пола до потолка, и свет из коридора бьёт в спальню стеной.
	auto Lintel = [this](const TCHAR* Name, float X1, float Y1, float X2, float Y2)
	{
		const bool bHoriz = FMath::Abs(X2 - X1) >= FMath::Abs(Y2 - Y1);
		const float T = 0.16f;
		const float SX = bHoriz ? FMath::Abs(X2 - X1) : T;
		const float SY = bHoriz ? T : FMath::Abs(Y2 - Y1);
		Box(Name, FVector((X1 + X2) * 0.5f, (Y1 + Y2) * 0.5f, 2.41f), FVector(SX, SY, 0.78f),
			UKvProcMaterials::Get(EKvPalette::WallHall));
	};
	Lintel(TEXT("Lintel_Living"),   0.55f, 4.5f, 1.45f, 4.5f);
	Lintel(TEXT("Lintel_Bedroom"),  2.0f, 10.55f, 2.0f, 11.45f);
	Lintel(TEXT("Lintel_Entrance"), 0.45f, 13.5f, 1.35f, 13.5f);
	// Ванная и кладовая: проёмы были прорублены до ПОТОЛКА — над ними зияла
	// щель 2.02..2.80 м, через которую из коридора был виден верх ванной.
	Lintel(TEXT("Lintel_Bath"),    0.f, 6.0f, 0.f, 7.3f);
	Lintel(TEXT("Lintel_Storage"), 0.f, 10.35f, 0.f, 11.25f);

	// ---------- стены: те же проёмы, что в веб-срезе
	int32 W = 0;
	auto WallN = [this, &W](float X1, float Y1, float X2, float Y2, float H = 2.8f)
	{
		Wall(FString::Printf(TEXT("W_%02d"), W++), X1, Y1, X2, Y2, H);
	};

	// ---------- ОКНА ----------
	// В наружных стенах были вырублены проёмы на ВСЮ ВЫСОТУ: кухня получала
	// дыру 2.2 м от пола до потолка, спальня — 1.4 м. Игрок видел в них
	// пустоту за квартирой и «лунное» пятно на полу из ниоткуда.
	// Теперь это настоящие окна: подоконник 90 см, верх 2.3 м, стекло.
	auto Window = [this](const TCHAR* Name, float X, float Y1, float Y2)
	{
		const float Mid = (Y1 + Y2) * 0.5f;
		const float W = FMath::Abs(Y2 - Y1);
		const FString Base(Name);

		// подоконная часть 0..0.90
		Box(Base + TEXT("_Sill"), FVector(X, Mid, 0.45f), FVector(0.16f, W, 0.90f),
			UKvProcMaterials::Get(EKvPalette::WallHall));
		// верхняя часть 2.30..2.80
		Box(Base + TEXT("_Top"), FVector(X, Mid, 2.55f), FVector(0.16f, W, 0.50f),
			UKvProcMaterials::Get(EKvPalette::WallHall));
		// стекло: тонкое, холодное, утоплено в стену
		Box(Base + TEXT("_Glass"), FVector(X, Mid, 1.60f), FVector(0.04f, W - 0.10f, 1.40f),
			UKvProcMaterials::Get(EKvPalette::Mirror));
		// переплёт посередине — чтобы окно читалось как окно, а не как экран
		Box(Base + TEXT("_Mullion"), FVector(X - 0.03f, Mid, 1.60f), FVector(0.03f, 0.06f, 1.40f),
			UKvProcMaterials::Get(EKvPalette::Door));
	};

	// зал
	WallN(0.f, 0.f, 5.f, 0.f); WallN(0.f, 0.f, 0.f, 1.3f); WallN(0.f, 3.1f, 0.f, 4.5f);
	WallN(0.f, 4.5f, 0.55f, 4.5f); WallN(1.45f, 4.5f, 2.f, 4.5f); WallN(2.f, 4.5f, 5.f, 4.5f);
	WallN(5.f, 0.f, 5.f, 4.5f);
	// коридор
	WallN(0.f, 4.5f, 0.f, 6.f); WallN(0.f, 7.3f, 0.f, 9.6f); WallN(0.f, 9.6f, 0.f, 10.35f); WallN(0.f, 11.25f, 0.f, 13.5f);
	WallN(2.f, 5.6f, 2.f, 6.f); WallN(2.f, 6.f, 2.f, 10.55f); WallN(2.f, 11.45f, 2.f, 13.5f);
	WallN(0.f, 13.5f, 0.45f, 13.5f); WallN(1.35f, 13.5f, 2.f, 13.5f);
	// кухня
	// ЗАПЛАТКА: зал кончается на X=5, кухня начинается на X=2 по Y. Участок
	// Y=4.5 от X=5 до X=6 оставался открытым наружу — зал «проваливался» в пустоту.
	WallN(5.f, 4.5f, 6.f, 4.5f);
	WallN(6.f, 4.5f, 6.f, 6.4f); WallN(6.f, 8.6f, 6.f, 9.5f); WallN(2.f, 9.5f, 6.f, 9.5f);
	// спальня
	// ЗАПЛАТКА: кухня/спальня начинаются по Y=9.5, а коридор (X=0..2) тянется
	// дальше на север. Участок Y=9.5 от X=0 до X=2 — сплошная дыра на улицу.
	WallN(0.f, 9.5f, 2.f, 9.5f);
	WallN(6.2f, 9.5f, 6.2f, 11.0f); WallN(6.2f, 12.4f, 6.2f, 13.5f); WallN(2.f, 13.5f, 6.2f, 13.5f);
	// ванная и кладовка
	WallN(-2.6f, 6.f, 0.f, 6.f); WallN(-2.6f, 9.6f, 0.f, 9.6f);
	WallN(-2.6f, 6.f, -2.6f, 9.6f); WallN(-2.6f, 9.6f, -2.6f, 12.6f); WallN(-2.6f, 12.6f, 0.f, 12.6f);
	// ЗАПЛАТКА: кладовка кончается на (0, 12.6), а входная стена идёт по Y=13.5.
	// Без этого участка оставалась дыра 0.9 м в внешний мир — через неё игрок
	// видел пустоту за квартирой с самого начала (старт в спальне, рядом).
	WallN(0.f, 12.6f, 0.f, 13.5f);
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
	// Свет в канделах (cd): точка 2000+ на 2.5 м — это уже «фонарь», а не лампа.
	// Радиус — метры, билдер сам переводит в сантиметры.
	Lamp(TEXT("Lamp_Hall_Mid"),   FVector(1.0f, 9.0f, 2.55f),   110.f, 5.0f, 2700.f, true,  false);
	Lamp(TEXT("Lamp_Hall_Far"),   FVector(1.0f, 12.4f, 2.55f),   85.f, 4.6f, 2700.f, true,  false);
	Lamp(TEXT("Lamp_Kitchen"),    FVector(4.4f, 7.2f, 2.45f),    95.f, 5.2f, 2900.f, true,  false);
	Lamp(TEXT("Lamp_Bedroom"),    FVector(4.1f, 11.8f, 2.50f),   80.f, 5.0f, 2800.f, false, false);
	Lamp(TEXT("Lamp_Nightstand"), FVector(5.75f, 12.35f, 1.05f), 22.f, 2.2f, 2300.f, false, false);
	Lamp(TEXT("Lamp_Living"),     FVector(4.4f, 3.4f, 1.95f),    70.f, 4.8f, 2700.f, false, false);
	Lamp(TEXT("Lamp_Stair"),      FVector(1.0f, 15.4f, 2.6f),   160.f, 7.0f, 3000.f, false, true);
	// «Луна» в окнах: холодные пятна на полу спальни и кухни
	// Луна бьёт ОТ окна: спальня — окно на X=6.2, Y 11.0..12.4.
	// Раньше свет стоял на (2.45, 13.15) — в дальнем углу у двери, то есть
	// пятно «из окна» висело там, где окна нет.
	Lamp(TEXT("Moon_Bedroom"),    FVector(5.60f, 11.70f, 1.9f),  38.f, 3.4f, 8200.f, false, false);
	Lamp(TEXT("Moon_Kitchen"),    FVector(5.7f, 7.6f, 1.9f),     32.f, 3.2f, 8200.f, false, false);

	// ---------- плафоны: маленький кубик под потолком, из которого идёт свет
	{
		struct FLampHead { const TCHAR* Name; float X, Y, Z; };
		const FLampHead Heads[] = {
			{ TEXT("Plafond_HallMid"),   1.0f, 9.0f, 2.66f },
			{ TEXT("Plafond_HallFar"),   1.0f, 12.4f, 2.66f },
			{ TEXT("Plafond_Kitchen"),   4.4f, 7.2f, 2.60f },
			{ TEXT("Plafond_Bedroom"),   4.1f, 11.8f, 2.62f },
			{ TEXT("Plafond_Stair"),     1.0f, 15.4f, 2.72f },
		};
		for (const FLampHead& H : Heads)
		{
			Box(FString(H.Name), FVector(H.X, H.Y, H.Z), FVector(0.28f, 0.28f, 0.10f),
				UKvProcMaterials::Get(EKvPalette::Ceiling));
		}
	}

	// ---------- мебель
	// Всё из тех же кубов: без единого ассета, но комната перестаёт быть
	// коробкой и читается как жилая. Мебель стоит у стен, не перекрывая
	// проходы и не заслоняя точки интерактива.
	{
		UMaterialInterface* Wood  = UKvProcMaterials::Get(EKvPalette::Door);
		UMaterialInterface* Soft  = UKvProcMaterials::Get(EKvPalette::WallBedroom);
		UMaterialInterface* Fabric= UKvProcMaterials::Get(EKvPalette::WallKitchen);

		// --- зал: диван, кресло, столик, ковёр, шкаф
		Box(TEXT("Sofa_Base"),   FVector(2.4f, 0.55f, 0.22f), FVector(2.2f, 0.85f, 0.44f), Soft);
		Box(TEXT("Sofa_Back"),   FVector(2.4f, 0.20f, 0.62f), FVector(2.2f, 0.22f, 0.80f), Soft);
		Box(TEXT("Sofa_ArmL"),   FVector(1.35f, 0.55f, 0.50f), FVector(0.20f, 0.85f, 0.56f), Soft);
		Box(TEXT("Sofa_ArmR"),   FVector(3.45f, 0.55f, 0.50f), FVector(0.20f, 0.85f, 0.56f), Soft);
		Box(TEXT("Armchair"),    FVector(4.35f, 2.1f, 0.22f), FVector(0.85f, 0.85f, 0.44f), Fabric);
		Box(TEXT("Armchair_Bk"), FVector(4.55f, 2.1f, 0.60f), FVector(0.22f, 0.85f, 0.76f), Fabric);
		Box(TEXT("CoffeeTable"), FVector(2.6f, 2.0f, 0.20f), FVector(1.3f, 0.65f, 0.06f), Wood);
		Box(TEXT("CoffeeLeg_1"), FVector(2.05f, 1.75f, 0.10f), FVector(0.07f, 0.07f, 0.20f), Wood);
		Box(TEXT("CoffeeLeg_2"), FVector(3.15f, 1.75f, 0.10f), FVector(0.07f, 0.07f, 0.20f), Wood);
		Box(TEXT("CoffeeLeg_3"), FVector(2.05f, 2.25f, 0.10f), FVector(0.07f, 0.07f, 0.20f), Wood);
		Box(TEXT("CoffeeLeg_4"), FVector(3.15f, 2.25f, 0.10f), FVector(0.07f, 0.07f, 0.20f), Wood);
		Box(TEXT("Rug_Living"),  FVector(2.7f, 2.3f, 0.012f), FVector(2.6f, 1.8f, 0.02f), Fabric);
		Box(TEXT("Wardrobe"),    FVector(0.45f, 2.4f, 1.0f), FVector(0.6f, 1.5f, 2.0f), Wood);
		Box(TEXT("Bookshelf"),   FVector(4.7f, 1.0f, 0.9f), FVector(0.35f, 1.6f, 1.8f), Wood);

		// --- спальня: кровать, тумбы, шкаф, ковёр
		Box(TEXT("Bed_Base"),    FVector(4.3f, 12.45f, 0.25f), FVector(1.6f, 1.9f, 0.50f), Wood);
		Box(TEXT("Bed_Mattress"),FVector(4.3f, 12.45f, 0.56f), FVector(1.52f, 1.82f, 0.22f), Soft);
		Box(TEXT("Bed_Pillow"),  FVector(4.3f, 13.15f, 0.72f), FVector(1.1f, 0.40f, 0.16f), Fabric);
		Box(TEXT("Bed_Headboard"), FVector(4.3f, 13.28f, 0.75f), FVector(1.7f, 0.10f, 1.10f), Wood);
		Box(TEXT("Nightstand_L"),FVector(3.25f, 13.05f, 0.28f), FVector(0.5f, 0.45f, 0.56f), Wood);
		Box(TEXT("Nightstand_R"),FVector(5.35f, 13.05f, 0.28f), FVector(0.5f, 0.45f, 0.56f), Wood);
		Box(TEXT("BedroomWardrobe"), FVector(2.35f, 12.5f, 1.05f), FVector(0.6f, 1.5f, 2.1f), Wood);
		Box(TEXT("Rug_Bedroom"), FVector(4.3f, 10.6f, 0.012f), FVector(2.4f, 1.5f, 0.02f), Fabric);

		// --- кухня: гарнитур, стол, стулья, холодильник, раковина
		Box(TEXT("KitchenRun"),  FVector(3.97f, 5.35f, 0.42f), FVector(3.9f, 0.60f, 0.84f), Wood);
		Box(TEXT("KitchenTop"),  FVector(3.97f, 5.35f, 0.88f), FVector(3.96f, 0.64f, 0.06f), Soft);
		Box(TEXT("KitchenUpper"),FVector(3.97f, 4.92f, 2.05f), FVector(3.9f, 0.34f, 0.70f), Wood);
		Box(TEXT("Sink"),        FVector(3.0f, 5.35f, 0.905f), FVector(0.55f, 0.42f, 0.04f), Fabric);
		Box(TEXT("Fridge"),      FVector(5.6f, 5.2f, 0.85f), FVector(0.66f, 0.68f, 1.70f), Soft);
		Box(TEXT("KitchenTable"),FVector(4.2f, 7.6f, 0.72f), FVector(1.2f, 0.9f, 0.06f), Wood);
		Box(TEXT("TableLeg_1"),  FVector(3.68f, 7.22f, 0.36f), FVector(0.07f, 0.07f, 0.72f), Wood);
		Box(TEXT("TableLeg_2"),  FVector(4.72f, 7.22f, 0.36f), FVector(0.07f, 0.07f, 0.72f), Wood);
		Box(TEXT("TableLeg_3"),  FVector(3.68f, 7.98f, 0.36f), FVector(0.07f, 0.07f, 0.72f), Wood);
		Box(TEXT("TableLeg_4"),  FVector(4.72f, 7.98f, 0.36f), FVector(0.07f, 0.07f, 0.72f), Wood);
		Box(TEXT("Chair_1"),     FVector(4.2f, 6.85f, 0.44f), FVector(0.42f, 0.42f, 0.05f), Wood);
		Box(TEXT("Chair_1_Back"),FVector(4.2f, 6.66f, 0.72f), FVector(0.42f, 0.06f, 0.52f), Wood);
		Box(TEXT("Chair_2"),     FVector(4.2f, 8.35f, 0.44f), FVector(0.42f, 0.42f, 0.05f), Wood);
		Box(TEXT("Chair_2_Back"),FVector(4.2f, 8.54f, 0.72f), FVector(0.42f, 0.06f, 0.52f), Wood);
		// две чашки на столе — та самая деталь из сценария
		Box(TEXT("Cup_1"),       FVector(3.95f, 7.5f, 0.78f), FVector(0.09f, 0.09f, 0.10f), Soft);
		Box(TEXT("Cup_2"),       FVector(4.45f, 7.72f, 0.78f), FVector(0.09f, 0.09f, 0.10f), Soft);

		// --- коридор: вешалка, зеркало-подставка, комод
		Box(TEXT("HallConsole"), FVector(0.42f, 8.2f, 0.40f), FVector(0.55f, 1.2f, 0.80f), Wood);
		Box(TEXT("CoatRack"),    FVector(1.75f, 5.05f, 0.9f), FVector(0.12f, 0.12f, 1.8f), Wood);
		Box(TEXT("CoatRack_Base"),FVector(1.75f, 5.05f, 0.02f), FVector(0.5f, 0.5f, 0.04f), Wood);

		// --- ванная: ванна, раковина, унитаз
		Box(TEXT("Bathtub"),     FVector(-1.9f, 8.6f, 0.28f), FVector(1.3f, 0.72f, 0.56f), Soft);
		Box(TEXT("BathSink"),    FVector(-2.25f, 7.2f, 0.42f), FVector(0.55f, 0.45f, 0.84f), Soft);
		Box(TEXT("Toilet"),      FVector(-0.45f, 6.6f, 0.22f), FVector(0.42f, 0.55f, 0.44f), Soft);

		// Ванная была почти пустой: ванна, раковина, унитаз — и всё. Добавляем
		// то, обо что спотыкается взгляд в реальной ванной.
		Box(TEXT("BathTowelRail"), FVector(-2.46f, 8.30f, 1.35f), FVector(0.04f, 0.62f, 0.05f), Wood);
		Box(TEXT("BathTowel"),     FVector(-2.44f, 8.45f, 1.10f), FVector(0.03f, 0.34f, 0.46f), Fabric);
		Box(TEXT("BathShelf"),     FVector(-2.30f, 9.20f, 1.60f), FVector(0.28f, 0.60f, 0.04f), Wood);
		Box(TEXT("BathBottle_1"),  FVector(-2.30f, 9.05f, 1.72f), FVector(0.07f, 0.07f, 0.20f), Soft);
		Box(TEXT("BathBottle_2"),  FVector(-2.30f, 9.28f, 1.70f), FVector(0.06f, 0.06f, 0.16f), Soft);
		Box(TEXT("BathRug"),       FVector(-1.30f, 7.60f, 0.008f), FVector(0.90f, 0.55f, 0.016f), Fabric);

		// --- кладовая: раньше тут не было НИ ОДНОГО объекта, просто пустая комната
		Box(TEXT("StorageShelf_1"), FVector(-2.05f, 9.85f, 0.90f), FVector(0.85f, 0.55f, 1.80f), Wood);
		Box(TEXT("StorageShelf_2"), FVector(-2.05f, 11.60f, 0.90f), FVector(0.85f, 0.55f, 1.80f), Wood);
		Box(TEXT("StorageBox_1"),   FVector(-2.05f, 9.85f, 1.62f), FVector(0.52f, 0.40f, 0.32f), Soft);
		Box(TEXT("StorageBox_2"),   FVector(-2.05f, 9.85f, 1.18f), FVector(0.46f, 0.36f, 0.26f), Soft);
		Box(TEXT("StorageBox_3"),   FVector(-2.05f, 11.60f, 0.42f), FVector(0.48f, 0.38f, 0.30f), Soft);
		Box(TEXT("StorageCoat"),    FVector(-0.55f, 12.20f, 1.10f), FVector(0.30f, 0.42f, 1.50f), Fabric);
		Box(TEXT("StorageSuitcase"),FVector(-1.20f, 12.10f, 0.16f), FVector(0.62f, 0.42f, 0.32f), Wood);
		Box(TEXT("StorageJar_1"),   FVector(-2.05f, 9.85f, 1.34f), FVector(0.14f, 0.14f, 0.22f), Soft);
		Box(TEXT("StorageJar_2"),   FVector(-2.28f, 9.85f, 1.34f), FVector(0.12f, 0.12f, 0.20f), Soft);

		// --- подоконники и шторы на кухне и в спальне
		// Шторы не статичны: через открытую створку тянет, и ткань еле
		// заметно ходит. См. AKvSubtleMotion — это и есть весь эффект
		// «комната живая», без него интерьер читается как макет.
		AActor* KC = Box(TEXT("KitchenCurtain"), FVector(6.16f, 7.50f, 1.55f), FVector(0.06f, 1.5f, 1.5f), Fabric);
		AActor* BC = Box(TEXT("BedroomCurtain"), FVector(6.16f, 11.70f, 1.55f), FVector(0.06f, 1.3f, 1.5f), Fabric);
		Sway(KC, 1.4f, 0.22f, 0.0f);
		// Фаза спальни сдвинута: две шторы в одном коридоре кадра,
		// качающиеся синхронно, выдают, что это одна анимация на всех.
		Sway(BC, 1.1f, 0.19f, 2.4f);

		// --- лестничная клетка: перила, почтовые ящики, лампа
		Box(TEXT("StairRail"),   FVector(3.35f, 15.6f, 1.0f), FVector(0.07f, 4.6f, 0.07f), Wood);
		Box(TEXT("Mailbox_1"),   FVector(-1.35f, 14.3f, 1.45f), FVector(0.18f, 0.34f, 0.26f), Soft);
		Box(TEXT("Mailbox_2"),   FVector(-1.35f, 14.75f, 1.45f), FVector(0.18f, 0.34f, 0.26f), Soft);
		Box(TEXT("Mailbox_3"),   FVector(-1.35f, 15.2f, 1.45f), FVector(0.18f, 0.34f, 0.26f), Soft);
	}

	// ---------- интерактив
	// Предметы висят НА стене, а не внутри неё: стена 16 см, значит центр
	// предмета на 8+3 = 11 см внутрь от осевой линии стены.
	Prop(TEXT("KV_Clock"),  FVector(5.89f, 7.90f, 1.80f), TEXT("clock_kitchen"), TEXT("Посмотреть на часы"));
		// Зеркало — на ГЛУХОЙ части стены (окно спальни занимает Y 11.0..12.4).
	// Раньше оно висело на Y=11.90, ровно посреди окна: стекло в стекле.
	Prop(TEXT("KV_Mirror"), FVector(6.09f, 10.30f, 1.55f), TEXT("mirror_bed"),   TEXT("Посмотреть в зеркало"));
	// Второе и третье зеркала: в веб-прототипе их было три, и обработчик
	// сюжета на mirror_hall / mirror_bath написан — но самих зеркал никто
	// не строил: в квартире стояли два серых куба из «ткани». Обработчик
	// был мёртвой веткой, а обещание «в зеркале видно кого-то за спиной»
	// сработать не могло.
	// Коридор: консоль у стены X=0 (Y≈8.2), зеркало над ней, лицом в +X.
	// Стена X=0 — толщиной 16 см, середина на X=0, значит лицо на 0.09.
	Prop(TEXT("KV_MirrorHall"), FVector(0.09f, 8.20f, 1.55f), TEXT("mirror_hall"), TEXT("Посмотреть в зеркало"));
	// Ванная: стена X=-2.6, раковина на (-2.25, 7.2); зеркало над ней, лицом в +X.
	Prop(TEXT("KV_MirrorBath"), FVector(-2.51f, 7.20f, 1.45f), TEXT("mirror_bath"), TEXT("Посмотреть в зеркало"));
	Prop(TEXT("KV_Switch"), FVector(1.89f, 12.30f, 1.30f), TEXT("switch"),        TEXT("Выключатель"));

	// Проёмы: зал 0.55..1.45 по X (стена вдоль X) → створка идёт по +X, yaw 90.
	// Спальня 10.6..11.4 по Y (стена вдоль Y) → створка по +Y, yaw 0.
	// Вход 0.45..1.35 по X (стена вдоль X) → створка по +X, yaw 90.
	Door(TEXT("KV_Door_Living"),   FVector(1.45f, 4.5f, 0.f),   90.f, TEXT("door_living"),   false);
	AKvDoorActor* BedroomDoor = Door(TEXT("KV_Door_Bedroom"), FVector(2.0f, 10.55f, 0.f), 0.f, TEXT("door_bedroom"), false);
	if (BedroomDoor)
	{
		// Отрицательный угол открывает створку в +X, то есть внутрь спальни.
		// Положительный распахивал её в коридор шириной 2 м — прямо в игрока.
		BedroomDoor->OpenAngle = -88.f;
	}
	Door(TEXT("KV_Door_Entrance"), FVector(1.35f, 13.5f, 0.f),  90.f, TEXT("door_entrance"), true);

	// Ванная и кладовая были ГОЛЫМИ ПРОЁМАМИ: стена вырублена, перемычка
	// сверху есть, а двери нет. В коридоре — две дыры в тёмные комнаты,
	// и это читается как недоделка, а не как замысел. Обе двери ставятся
	// на стену X=0: створка идёт по +Y, значит yaw 0 и петля в начале проёма.
	Door(TEXT("KV_Door_Bath"),    FVector(0.f, 6.0f,  0.f), 0.f, TEXT("door_bath"),    false);
	Door(TEXT("KV_Door_Storage"), FVector(0.f, 10.35f, 0.f), 0.f, TEXT("door_storage"), false);

	// окна в наружных стенах (X=6 — кухня, X=6.2 — спальня)
	Window(TEXT("Win_Kitchen"), 6.0f, 6.4f, 8.6f);
	Window(TEXT("Win_Bedroom"), 6.2f, 11.0f, 12.4f);
	// Окно ЗАЛА: в стене X=0 был вырублен проём Y 1.3..3.1, а окна в нём
	// не было — дыра 1.8 метра прямо на улицу. Именно оттуда на старте
	// «дуло», и оттуда видно ночное небо сквозь стену гостиной.
	Window(TEXT("Win_Living"), 0.f, 1.3f, 3.1f);

	// глазок ставим чуть за стеной: камера должна оказаться на площадке, а не в коридоре.
	// yaw 90 — взгляд вдоль +Y, наружу из квартиры.
	Peephole(FVector(0.9f, 13.62f, 1.55f), 90.f);

	UE_LOG(LogKvartira, Log, TEXT("квартира построена: %d стен, свет, интерактив"), W);
}
