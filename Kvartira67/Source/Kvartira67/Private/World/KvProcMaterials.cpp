#include "World/KvProcMaterials.h"
#include "Kvartira67.h"

#include "Engine/Texture.h"
#include "Engine/Texture2D.h"
#include "Serialization/BulkData.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

// ВАЖНО: выражения материала и MaterialShared живут ТОЛЬКО в редакторе.
// Без этого #if сборка Game/Shipping падает на «cannot open include file:
// MaterialExpressionTextureSampleParameter2D.h» — файла в установленном
// движке просто нет для не-редакторских целей.
#if WITH_EDITOR
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "MaterialShared.h"
#endif
#include "Materials/MaterialInterface.h"
#include "UObject/UObjectGlobals.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/World.h"

namespace
{
	// ВАЖНО: сырой UMaterialInterface* в статической TMap — это НЕ ссылка,
	// которую видит сборщик мусора. Материалы создаются как transient и
	// живут только в GCache; после первого же прохода GC они собирались,
	// и указатели в кэше становились висячими. Проявлялось так: первые
	// секунды квартира нормальная, потом стены разом сереют или игра
	// падает при MaterialInstanceDynamic::Create на освобождённом объекте.
	//
	// Держим их в корне, как и положено долгоживущему кэшу.
	TMap<uint8, UMaterialInterface*> GCache;

	/** Регистрирует объект в корне GC и запоминает, что уже зарегистрирован. */
	void RootAndCache(uint8 Key, UMaterialInterface* Mat)
	{
		if (!Mat) return;
		Mat->AddToRoot();
		GCache.Add(Key, Mat);
	}

	/** Снимает с корня — вызывается только из ResetCache. */
	void UnrootCache()
	{
		for (TPair<uint8, UMaterialInterface*>& Pair : GCache)
		{
			if (IsValid(Pair.Value)) Pair.Value->RemoveFromRoot();
		}
		GCache.Empty();
	}

	// Процедурные текстуры: детерминированный шум без RNG — чтобы картинка не «кипела» между запусками.
	float Hash(int32 X, int32 Y, int32 Seed)
	{
		uint32 H = static_cast<uint32>(X * 374761393 + Y * 668265263 + Seed * 1442695040888963407ull);
		H = (H ^ (H >> 13)) * 1274126177u;
		return (H ^ (H >> 16)) / 4294967295.f;
	}

	float Noise2D(float X, float Y, int32 Seed)
	{
		const int32 IX = FMath::FloorToInt(X), IY = FMath::FloorToInt(Y);
		const float FX = X - IX, FY = Y - IY;
		const float A = Hash(IX, IY, Seed), B = Hash(IX + 1, IY, Seed);
		const float C = Hash(IX, IY + 1, Seed), D = Hash(IX + 1, IY + 1, Seed);
		const float U = FX * FX * (3.f - 2.f * FX), V = FY * FY * (3.f - 2.f * FY);
		return FMath::Lerp(FMath::Lerp(A, B, U), FMath::Lerp(C, D, U), V);
	}

	FColor Blend(const FColor& A, const FColor& B, float T)
	{
		T = FMath::Clamp(T, 0.f, 1.f);
		return FColor(
			static_cast<uint8>(FMath::Lerp(A.R, B.R, T)),
			static_cast<uint8>(FMath::Lerp(A.G, B.G, T)),
			static_cast<uint8>(FMath::Lerp(A.B, B.B, T)),
			255);
	}
}

UMaterial* UKvProcMaterials::MakeBaseMaterial()
{
	// Свой материал: TextureSampleParameter2D(BaseColorTexture) * VertexColor -> BaseColor.
	//
	// Зачем: /Engine/BasicShapes/BasicShapeMaterial имеет ТОЛЬКО параметры Color и
	// Roughness. Параметра текстуры у него нет, поэтому SetTextureParameterValue
	// молча ничего не делал и стены оставались плоским пластиком без обоев.
	//
	// ВАЖНО: сборка выражения через ExpressionCollection + BaseColor.Expression —
	// единственный работающий способ в UE 5.1+. Просто присвоить BaseColor.Expression
	// недостаточно: выражение обязано быть в коллекции, иначе компилятор шейдера
	// ругается «Texture() без GetReferencedTexture» и материал выходит пустым.
	//
	// Собираем один раз: повторная компиляция шейдера на каждый вызов была бы
	// катастрофой для загрузки.
	static UMaterial* Cached = nullptr;
	static bool bTried = false;
	if (bTried) return Cached;
	bTried = true;

#if WITH_EDITOR
	UMaterial* Mat = NewObject<UMaterial>(GetTransientPackage(), TEXT("M_KvBase"));
	if (!Mat) return nullptr;

	// Базовый материал обязан жить столько же, сколько процесс: это корень
	// для ВСЕХ MID квартиры. Без AddToRoot первый же сборщик мусора его
	// заберёт, а Cached останется висячим — и каждое следующее
	// UMaterialInstanceDynamic::Create(Base) пойдёт по освобождённой памяти.
	Mat->AddToRoot();

	Mat->SetShadingModel(MSM_DefaultLit);
	Mat->TwoSided = false;

	UTexture2D* White = LoadObject<UTexture2D>(nullptr,
		TEXT("/Engine/EngineResources/WhiteSquareTexture.WhiteSquareTexture"));

	UMaterialExpressionTextureSampleParameter2D* Tex =
		NewObject<UMaterialExpressionTextureSampleParameter2D>(Mat);
	Tex->ParameterName = TEXT("BaseColorTexture");
	Tex->Texture = White;
	Tex->MaterialExpressionEditorX = -600;

	// Тон по палитре: цвет приходит из MID в Color, умножаем текстуру на него.
	UMaterialExpressionVectorParameter* Tint =
		NewObject<UMaterialExpressionVectorParameter>(Mat);
	Tint->ParameterName = TEXT("Color");
	Tint->DefaultValue = FLinearColor::White;
	Tint->MaterialExpressionEditorX = -600;
	Tint->MaterialExpressionEditorY = 200;

	UMaterialExpressionScalarParameter* Rough = NewObject<UMaterialExpressionScalarParameter>(Mat);
	Rough->ParameterName = TEXT("Roughness");
	Rough->DefaultValue = 0.92f;
	Rough->MaterialExpressionEditorX = -600;
	Rough->MaterialExpressionEditorY = 360;

	// МЕТАЛЛИЧНОСТЬ — ПАРАМЕТР.
	// Без неё зеркало физически не могло быть зеркалом: в базовом
	// материале был только Roughness, а Metallic оставался нулём для
	// всего. При Roughness 0.92 (как у обоев) даже идеально гладкая
	// поверхность отражала бы только блик лампы. Низкая Roughness
	// плюс Metallic дают Lumen настоящее отражение комнаты: у стены в
	// спальне появляется стекло, в котором видно то, что за спиной.
	// Именно от этого зависит центральная сцена игры.
	UMaterialExpressionScalarParameter* Metal = NewObject<UMaterialExpressionScalarParameter>(Mat);
	Metal->ParameterName = TEXT("Metallic");
	Metal->DefaultValue = 0.f;
	Metal->MaterialExpressionEditorX = -600;
	Metal->MaterialExpressionEditorY = 520;

	UMaterialExpressionMultiply* Mul = NewObject<UMaterialExpressionMultiply>(Mat);
	Mul->MaterialExpressionEditorX = -250;

	UMaterialEditorOnlyData* Ed = Mat->GetEditorOnlyData();
	if (!Ed) return nullptr;

	// Порядок обязателен: сначала в коллекцию, потом соединения.
	Ed->ExpressionCollection.AddExpression(Tex);
	Ed->ExpressionCollection.AddExpression(Tint);
	Ed->ExpressionCollection.AddExpression(Rough);
	Ed->ExpressionCollection.AddExpression(Metal);
	Ed->ExpressionCollection.AddExpression(Mul);

	Mul->A.Connect(0, Tex);
	Mul->B.Connect(0, Tint);
	Ed->BaseColor.Connect(0, Mul);
	Ed->Roughness.Connect(0, Rough);
	Ed->Metallic.Connect(0, Metal);

	Mat->PostEditChange();

	Cached = Mat;
	return Cached;
#else
	// В упакованной игре шейдер в рантайме не собрать — материала быть не может.
	// Возвращаем nullptr, вызывающий код возьмёт BasicShapeMaterial с параметром Color.
	return nullptr;
#endif
}

UTexture2D* UKvProcMaterials::MakeSolid(const FColor& C)
{
	const int32 S = 8;
	TArray<FColor> Data;
	Data.Init(C, S * S);

	UTexture2D* Tex = UTexture2D::CreateTransient(S, S, PF_B8G8R8A8);
	if (!Tex) return nullptr;
	Tex->SRGB = true;
	Tex->Filter = TF_Bilinear;
	// Защита: CreateTransient в редких случаях отдаёт текстуру без платформенных
	// данных или без мипов. Обращение к Mips[0] тогда — падение в первом же кадре.
	if (!Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0) return nullptr;
	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	void* Dest = Mip.BulkData.Lock(LOCK_READ_WRITE);
	if (!Dest) { Mip.BulkData.Unlock(); return nullptr; }
	FMemory::Memcpy(Dest, Data.GetData(), S * S * sizeof(FColor));
	Mip.BulkData.Unlock();
	Tex->UpdateResource();
	return Tex;
}

UTexture2D* UKvProcMaterials::MakeTexture(int32 TexSize, const FColor& Base, const FColor& Dark, const FColor& Light, int32 Kind, int32 Seed)
{
	TArray<FColor> Data;
	Data.SetNumUninitialized(TexSize * TexSize);

	for (int32 Y = 0; Y < TexSize; ++Y)
	{
		for (int32 X = 0; X < TexSize; ++X)
		{
			const float U = static_cast<float>(X) / TexSize;
			const float V = static_cast<float>(Y) / TexSize;
			FColor C = Base;

			// крупный «замыл» и мелкая крупа — общая основа для всех поверхностей
			const float Big = Noise2D(U * 5.f, V * 5.f, Seed);
			const float Fine = Noise2D(U * 90.f, V * 90.f, Seed + 7);
			C = Blend(C, Dark, (Big - 0.5f) * 0.35f + 0.08f);
			C = Blend(C, Light, FMath::Max(0.f, Fine - 0.62f) * 0.5f);

			switch (Kind)
			{
			case 0: // обои: вертикальные полосы + ромбовидный тиснёный мотив
			{
				const float Stripe = 0.5f + 0.5f * FMath::Sin(U * PI * 2.f * 7.f);
				C = Blend(C, Dark, Stripe * 0.10f);

				const float MX = FMath::Abs(FMath::Frac(U * 7.f) - 0.5f) * 2.f;
				const float MY = FMath::Abs(FMath::Frac(V * 11.f) - 0.5f) * 2.f;
				const float Diamond = 1.f - FMath::Clamp((MX + MY) * 1.6f, 0.f, 1.f);
				C = Blend(C, Light, Diamond * 0.22f);
				break;
			}
			case 1: // паркет: длинные планки со сдвигом
			{
				const int32 PlankH = TexSize / 10;
				const int32 PlankW = TexSize / 2;
				const int32 Row = Y / PlankH;
				const int32 Shift = (Row % 2) * (PlankW / 2);
				const int32 PX = (X + Shift) % TexSize;
				const int32 Plank = (Row * 7 + PX / PlankW) % 3;
				const float Grain = Noise2D(U * 60.f, V * 8.f + Row, Seed + Plank);
				C = Blend(C, Plank == 0 ? Dark : (Plank == 1 ? Base : Light), 0.30f + Grain * 0.25f);
				const bool bSeam = (Y % PlankH) < 2 || (PX % PlankW) < 2;
				if (bSeam) C = Blend(Dark, FColor(12, 10, 8), 0.75f);
				break;
			}
			case 2: // линолеум: мраморные прожилки
			{
				const float Warp = Noise2D(U * 3.f, V * 3.f, Seed + 3);
				const float Vein = FMath::Abs(FMath::Sin((U * 4.f + V * 2.f + Warp * 2.5f) * PI * 2.f));
				C = Blend(C, Light, FMath::Pow(1.f - Vein, 6.f) * 0.45f);
				C = Blend(C, Dark, FMath::Pow(Vein, 8.f) * 0.25f);
				break;
			}
			case 3: // плитка: швы и лёгкий глянец
			{
				const float TU = FMath::Frac(U * 6.f), TV = FMath::Frac(V * 6.f);
				const bool bGrout = TU < 0.045f || TV < 0.045f;
				C = bGrout ? FColor(150, 146, 136) : Blend(C, Light, 0.10f + Fine * 0.12f);
				break;
			}
			default: // бетон / стены подвала
			{
				const float Blotch = Noise2D(U * 12.f, V * 12.f, Seed + 11);
				C = Blend(C, Dark, FMath::Max(0.f, Blotch - 0.55f) * 0.7f);
				break;
			}
			}

			C.A = 255;
			Data[Y * TexSize + X] = C;
		}
	}

	UTexture2D* Tex = UTexture2D::CreateTransient(TexSize, TexSize, PF_B8G8R8A8);
	if (!Tex) return nullptr;

	Tex->SRGB = true;
	Tex->Filter = TF_Bilinear;
	Tex->AddressX = TA_Wrap;
	Tex->AddressY = TA_Wrap;

	// Защита: CreateTransient в редких случаях отдаёт текстуру без платформенных
	// данных или без мипов. Обращение к Mips[0] тогда — падение в первом же кадре.
	if (!Tex->GetPlatformData() || Tex->GetPlatformData()->Mips.Num() == 0) return nullptr;
	FTexture2DMipMap& Mip = Tex->GetPlatformData()->Mips[0];
	void* Dest = Mip.BulkData.Lock(LOCK_READ_WRITE);
	if (!Dest) { Mip.BulkData.Unlock(); return nullptr; }
	FMemory::Memcpy(Dest, Data.GetData(), TexSize * TexSize * sizeof(FColor));
	Mip.BulkData.Unlock();
	Tex->UpdateResource();

	return Tex;
}

UMaterialInterface* UKvProcMaterials::TryLoadContentMaterial(EKvPalette Palette)
{
	const TCHAR* Name = nullptr;
	switch (Palette)
	{
	case EKvPalette::WallHall:     Name = TEXT("M_WallHall"); break;
	case EKvPalette::WallBedroom:  Name = TEXT("M_WallBedroom"); break;
	case EKvPalette::WallKitchen:  Name = TEXT("M_WallKitchen"); break;
	case EKvPalette::Parlor:       Name = TEXT("M_Parquet"); break;
	case EKvPalette::Linoleum:     Name = TEXT("M_Linoleum"); break;
	case EKvPalette::Tile:         Name = TEXT("M_Tile"); break;
	case EKvPalette::Concrete:     Name = TEXT("M_Concrete"); break;
	case EKvPalette::Door:         Name = TEXT("M_Door"); break;
	case EKvPalette::DoorEntrance: Name = TEXT("M_DoorEntrance"); break;
	case EKvPalette::Ceiling:      Name = TEXT("M_Ceiling"); break;
	case EKvPalette::Mirror:       Name = TEXT("M_Mirror"); break;
	}
	if (!Name) return nullptr;

	const FString Path = FString::Printf(TEXT("/Game/Materials/%s.%s"), Name, Name);
	return LoadObject<UMaterialInterface>(nullptr, *Path);
}

UMaterialInstanceDynamic* UKvProcMaterials::MakeDynamic(EKvPalette Palette)
{
	// ВАЖНО: раньше здесь брался /Engine/BasicShapes/BasicShapeMaterial.
	// У него НЕТ параметров Color/BaseColor/BaseColorTexture — это голый серый
	// пластик, поэтому все Set*ParameterValue уходили в пустоту и квартира
	// выглядела серой. Теперь базовый материал собираем сами.
	UMaterialInterface* Base = MakeBaseMaterial();
	if (!Base)
	{
		// СВОЙ материал собрать нельзя (без WITH_EDITOR). Берём
		// BasicShapeMaterial — у него ЕСТЬ параметры Color и Roughness,
		// поэтому палитра хотя бы применяется.
		//
		// Раньше здесь стоял /Engine/EngineMaterials/DefaultMaterial —
		// у него параметров нет вообще, и ВСЕ SetVectorParameterValue
		// уходили в пустоту. В собранной игре вся квартира получалась
		// одного серого цвета: обои, пол, двери, кровать, зеркало —
		// всё одинаковое. В редакторе этого не видно, потому что там
		// MakeBaseMaterial возвращает настоящий материал.
		//
		// Комментарий в этом же файле на 35 строк выше утверждает, что
		// BasicShapeMaterial «имеет ТОЛЬКО Color и Roughness» — то есть
		// он недостаточен для текстуры обоев, но цвет через параметр
		// всё же принимает. Текстуры в билде всё равно недоступны:
		// MakeTexture работает только в редакторе.
		Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
	}
	if (!Base) Base = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/EngineMaterials/DefaultMaterial.DefaultMaterial"));
	if (!Base) return nullptr;

	// Владелец — GameInstance: материалы переживают смену уровня в рамках сессии.
	UObject* Outer = GetTransientPackage();
	if (GEngine)
	{
		// GetWorldContexts() отдаёт TIndirectArray, а не TArray: подставлять
		// ссылку на TArray нельзя, а range-for по нему работает как есть.
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			if (UWorld* W = Ctx.World())
			{
				if (UGameInstance* GI = W->GetGameInstance()) { Outer = GI; break; }
			}
		}
	}
	UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Base, Outer);
	if (!MID) return nullptr;

	FLinearColor Tint(1.f, 1.f, 1.f, 1.f);
	switch (Palette)
	{
	case EKvPalette::WallHall:     Tint = FLinearColor(0.52f, 0.44f, 0.33f); break;
	case EKvPalette::WallBedroom:  Tint = FLinearColor(0.49f, 0.42f, 0.36f); break;
	case EKvPalette::WallKitchen:  Tint = FLinearColor(0.46f, 0.48f, 0.39f); break;
	case EKvPalette::Parlor:       Tint = FLinearColor(0.26f, 0.17f, 0.10f); break;
	case EKvPalette::Linoleum:     Tint = FLinearColor(0.42f, 0.38f, 0.25f); break;
	case EKvPalette::Tile:         Tint = FLinearColor(0.55f, 0.55f, 0.52f); break;
	case EKvPalette::Concrete:     Tint = FLinearColor(0.30f, 0.30f, 0.28f); break;
	case EKvPalette::Door:         Tint = FLinearColor(0.28f, 0.20f, 0.13f); break;
	case EKvPalette::DoorEntrance: Tint = FLinearColor(0.20f, 0.14f, 0.10f); break;
	case EKvPalette::Ceiling:      Tint = FLinearColor(0.72f, 0.70f, 0.64f); break;
	// Зеркало: холодное, почти чёрное стекло. Единственный «металлический»
	// оттенок в палитре — на фоне тёплых обоев читается сразу.
	case EKvPalette::Mirror:       Tint = FLinearColor(0.10f, 0.12f, 0.14f); break;
	}

	MID->SetVectorParameterValue(FName("Color"), Tint);
	MID->SetVectorParameterValue(FName("BaseColor"), Tint);

	// ЗЕРКАЛО — ГЛАДКОЕ И МЕТАЛЛИЧНОЕ, ВСЁ ОСТАЛЬНОЕ — НЕТ.
	// У M_KvBase и у BasicShapeMaterial параметр Roughness есть, у
	// BasicShapeMaterial ещё и Roughness работает. Metallic есть только
	// у своего материала (в редакторе); в билде строка уйдёт в пустоту,
	// но там зеркало всё равно останется низкошероховатым — это уже
	// даёт блик и отражение Lumen.
	if (Palette == EKvPalette::Mirror)
	{
		MID->SetScalarParameterValue(FName("Roughness"), 0.07f);
		MID->SetScalarParameterValue(FName("Metallic"), 0.92f);
	}

	// Процедурная текстура: обои, паркет, линолеум, плитка, бетон.
	// Имена с суффиксом Color: Base/Dark/Light затеняли бы UMaterialInterface* Base
	// выше, и компилятор справедливо ругается на несовпадение типов.
	FColor BaseColor(255, 255, 255), DarkColor(200, 200, 200), LightColor(255, 255, 255);
	int32 Kind = 4; // бетон по умолчанию
	switch (Palette)
	{
	case EKvPalette::WallHall:     BaseColor = FColor(150, 130, 100); DarkColor = FColor(120, 102, 76);  LightColor = FColor(190, 172, 140); Kind = 0; break;
	case EKvPalette::WallBedroom:  BaseColor = FColor(145, 128, 112); DarkColor = FColor(112, 98, 88);   LightColor = FColor(180, 164, 148); Kind = 0; break;
	case EKvPalette::WallKitchen:  BaseColor = FColor(140, 145, 122); DarkColor = FColor(110, 115, 96);  LightColor = FColor(170, 175, 154); Kind = 0; break;
	case EKvPalette::Parlor:       BaseColor = FColor(92, 64, 42);    DarkColor = FColor(60, 40, 26);     LightColor = FColor(130, 96, 66);   Kind = 1; break;
	case EKvPalette::Linoleum:     BaseColor = FColor(118, 110, 82);  DarkColor = FColor(92, 86, 62);     LightColor = FColor(150, 142, 112); Kind = 2; break;
	case EKvPalette::Tile:         BaseColor = FColor(168, 166, 158); DarkColor = FColor(140, 138, 130);  LightColor = FColor(196, 194, 186); Kind = 3; break;
	case EKvPalette::Concrete:     BaseColor = FColor(104, 102, 96);  DarkColor = FColor(78, 76, 72);     LightColor = FColor(136, 134, 128); Kind = 4; break;
	case EKvPalette::Door:         BaseColor = FColor(96, 70, 46);    DarkColor = FColor(70, 50, 32);     LightColor = FColor(124, 96, 66);   Kind = 1; break;
	case EKvPalette::DoorEntrance: BaseColor = FColor(72, 50, 36);    DarkColor = FColor(52, 36, 26);     LightColor = FColor(96, 70, 50);    Kind = 4; break;
	case EKvPalette::Ceiling:      BaseColor = FColor(200, 196, 186); DarkColor = FColor(176, 172, 162);  LightColor = FColor(220, 216, 208); Kind = 4; break;
	// Зеркало: почти чёрное стекло с узким светлым бликом. Без своей ветки оно
	// брало бетон и выглядело шершавым куском стены, а не зеркалом.
	case EKvPalette::Mirror:       BaseColor = FColor(26, 30, 34);    DarkColor = FColor(14, 16, 20);    LightColor = FColor(70, 78, 86);    Kind = 4; break;
	}

	// ТЕКСТУРУ СТАВИМ ТОЛЬКО ЕСЛИ её кто-то примет.
	// BasicShapeMaterial (fallback без редактора) параметра BaseColorTexture
	// не имеет: SetTextureParameterValue молча уходит в пустоту. При этом
	// MakeTexture успевал создать 256x256 текстуру на каждую палитру —
	// одиннадцать штук по четверть мегабайта в никуда, плюс время на
	// генерацию шума при загрузке уровня.
	//
	// Проверяем по тому же признаку, что и раньше решал, какой материал
	// собран: есть ли свой M_KvBase (только в редакторе).
	if (MakeBaseMaterial() != nullptr)
	{
		if (UTexture2D* Tex = MakeTexture(256, BaseColor, DarkColor, LightColor, Kind, static_cast<int32>(Palette) + 17))
		{
			MID->SetTextureParameterValue(FName("BaseColorTexture"), Tex);
			MID->SetTextureParameterValue(FName("Texture"), Tex);
			MID->SetTextureParameterValue(FName("Diffuse"), Tex);
		}
	}
	return MID;
}

UMaterialInterface* UKvProcMaterials::Get(EKvPalette Palette)
{
	const uint8 Key = static_cast<uint8>(Palette);
	if (UMaterialInterface** Found = GCache.Find(Key))
	{
		return *Found;
	}

	UMaterialInterface* Result = TryLoadContentMaterial(Palette);
	if (!Result)
	{
		Result = MakeDynamic(Palette);
	}

	if (Result)
	{
		RootAndCache(Key, Result);
		if (Palette == EKvPalette::WallHall)
		{
			UE_LOG(LogKvartira, Log, TEXT("материалы: Content/Materials пуст — работаю на процедурных"));
		}
	}
	return Result;
}

void UKvProcMaterials::ResetCache()
{
	// Снимаем с корня: иначе загруженные материалы не освободятся до конца
	// процесса, а между сессиями их может накопиться много.
	UnrootCache();
}
