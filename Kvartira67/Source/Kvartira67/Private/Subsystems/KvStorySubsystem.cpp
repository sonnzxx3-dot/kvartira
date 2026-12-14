#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Core/KvCharacter.h"
#include "Core/KvPlayerController.h"
#include "Horror/KvCreature.h"
#include "UI/KvHud.h"
#include "World/KvRoomVolume.h"
#include "World/KvProcMaterials.h"
#include "World/KvDoorActor.h"
#include "Interaction/KvInteractableActor.h"
#include "World/KvAtmosphere.h"
#include "World/KvFlickerLight.h"
#include "Components/PointLightComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Components/MeshComponent.h"
// GetScaledBoxExtent у комнаты: тип UBoxComponent объявлен вперёд в
// заголовке, а вызываем мы его метод — нужен полный тип.
#include "Components/BoxComponent.h"

#include "Engine/World.h"
// AActor::StaticClass() для лампы в щели — явно, а не через цепочку
// Character.h → Pawn.h → Actor.h: транзитивные include ломаются при
// любой перестановке в движке.
#include "GameFramework/Actor.h"
#include "Engine/StaticMeshActor.h"
#include "Components/StaticMeshComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Pawn.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"
#include "EngineUtils.h"

namespace KvText
{
	static const FText ClockWrong = FText::FromString(TEXT("Часы показывают 23:67. Они идут. Но не вперёд."));
	static const FText WakeLine  = FText::FromString(TEXT("Ты не помнишь, как здесь оказался."));
	static const FText KnockLine = FText::FromString(TEXT("Стук. Три раза. Со стороны входной двери."));
	static const FText PeepholeLine = FText::FromString(TEXT("Лестничная клетка. Лампа мигает."));
	static const FText FigureLine = FText::FromString(TEXT("На площадке появился человек. Он смотрит прямо в глазок."));
	static const FText NoteLine = FText::FromString(TEXT("«Погаси свет. Закрой дверь. Смотри». Почерк детский."));
	static const FText MirrorLine = FText::FromString(TEXT("Ты смотришь в зеркало. Зеркало смотрит в ответ."));
}

void UKvStorySubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);
	ResetStory();
}

void UKvStorySubsystem::Deinitialize()
{
	Super::Deinitialize();
}

void UKvStorySubsystem::ResetStory()
{
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(KnockTimerA);
		W->GetTimerManager().ClearTimer(KnockTimerB);
		W->GetTimerManager().ClearTimer(ClockJitterTimer);
		W->GetTimerManager().ClearTimer(FinalTimer);
		// WakeTimer тоже надо гасить: иначе после рестарта «просыпание» может
		// прилететь дважды — от старого таймера и от нового StartStory.
		W->GetTimerManager().ClearTimer(WakeTimer);

		// Все отложенные реплики прошлой игры. Без этого в новую игру
		// прилетали субтитры из старой: «В конце коридора кто-то стоял»,
		// «Ещё раз. Дважды», записка на зеркале и карточка концовки.
		W->GetTimerManager().ClearTimer(HallFigureTimer);
		W->GetTimerManager().ClearTimer(KnockDelayTimer);
		W->GetTimerManager().ClearTimer(MirrorLineTimer);
		W->GetTimerManager().ClearTimer(NoteSpawnTimer);
		W->GetTimerManager().ClearTimer(DoorWarnTimer);
		W->GetTimerManager().ClearTimer(DoorGapTimer);
		// Свет в щели: актор-держатель лампы уничтожаем целиком. Просто
		// погасить недостаточно — при следующем сюжете SetDoorGapGlow увидел
		// бы «уже 0» и не стал бы ничего делать, а лампа осталась бы жить
		// в подъезде новой игры.
		if (DoorGapActor)
		{
			DoorGapActor->Destroy();
			DoorGapActor = nullptr;
			DoorGapLight = nullptr;
		}
		DoorGapGlow = -1.f;
		W->GetTimerManager().ClearTimer(EndingDelayTimer);
		W->GetTimerManager().ClearTimer(FigureHideTimer);
	}

	Tasks.Reset();
	Chapter = EKvChapter::Wake;
	Ending = EKvEnding::None;
	ClockMinutes = 23 * 60 + 47;
	bClockJitter = false;
	bJournalOpen = false;
	bPeepholeOpen = false;
	bPeepholeArrived = false;
	bHallFigure = false;
	bHallMirrorSeen = false;
	bBathMirrorSeen = false;
	HallInTime = -1.f;
	PeepholeOpenTime = -1.f;
	RitualGazeTime = 0.f;
	NoteCooldown = 0.f;
	bHallEntered = false;
	bKitchenEntered = false;
	bBedroomEntered = false;
	bBedroomEnteredFirstTime = false;
	bWokeUp = bSawClock = bKnocked = bLookedThroughPeephole = false;
	bNoteRead = bLightsOff = bBedroomDoorClosed = bRitualDone = false;
	MirrorLookAccum = 0.f;
	ClockTickAccum = 0.f;
	ClockMinAccum = 0.f;
	bClockFreed = false;
	Fear = 0.f;

	// Записка не должна висеть на зеркале в новой игре: её ещё не «написали».
	if (NoteActor.IsValid())
	{
		NoteActor->Destroy();
	}
	NoteActor.Reset();
	bStoryStarted = false;
	HudPrompt = FText::GetEmpty();
	EntranceTryCount = 0;
	MirrorDread = 0.f;
	// кэш компонента зеркала сбрасываем: после новой игры актор может
	// оказаться другим, и держать старый указатель незачем
	MirrorMesh.Reset();
	MirrorMID.Reset();
}

void UKvStorySubsystem::StartStory()
{
	if (bStoryStarted) return;
	bStoryStarted = true;

	if (UWorld* W = GetWorld())
	{
		if (APlayerController* PC = W->GetFirstPlayerController())
		{
			PlayerCharacter = Cast<AKvCharacter>(PC->GetPawn());
		}
	}

	// Помечаем стартовую комнату как «уже посещённую» — но НЕ спальню: игрок
	// в ней просыпается, и реплика про спальню должна прозвучать позже, когда
	// он очнётся. Вступление всё равно идёт первым (см. bWokeUp ниже).
	if (PlayerCharacter.IsValid())
	{
		const FName StartRoom = GetRoomAt(PlayerCharacter->GetActorLocation());
		// Спальню НЕ помечаем посещённой: игрок в ней просыпается, и реплика
		// «Спальня Веры. Здесь всё осталось как было» должна прозвучать, когда
		// он встанет и оглядится. Иначе этот сюжетный бит не срабатывал вообще
		// (EnterBedroomBeat вызывался только при ВХОДЕ в комнату, а входа не было).
		if (StartRoom == TEXT("hall")) bHallEntered = true;
		else if (StartRoom == TEXT("kitchen")) bKitchenEntered = true;
	}

	AddTask(TEXT("wake"), FText::FromString(TEXT("Встать с кровати")));
	AddTask(TEXT("hall"), FText::FromString(TEXT("Выйти в коридор")));
	AddTask(TEXT("clock"), FText::FromString(TEXT("Посмотреть на часы на кухне")));
	AddTask(TEXT("knock"), FText::FromString(TEXT("Проверить, кто стучал")));
	AddTask(TEXT("mirror"), FText::FromString(TEXT("Найти зеркало в спальне")));

	SetClock(23 * 60 + 47);

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->SetFear(0.12f);
	}

	// вступление: герой «приходит в себя» на кровати
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(WakeTimer);
		W->GetTimerManager().SetTimer(WakeTimer, [this]()
		{
			bWokeUp = true;
			CompleteTask(TEXT("wake"));
			ShowSubtitle(KvText::WakeLine, 5.2f);
		}, 5.2f, false);
	}
}

void UKvStorySubsystem::TickStory(float DeltaSeconds, const FVector& PlayerLocation, const FVector& EyeLocation, const FVector& EyeForward)
{
	if (!bStoryStarted) return;

	TickClock(DeltaSeconds);
	TickZoneTriggers(DeltaSeconds, PlayerLocation, EyeLocation, EyeForward);
	TickRitual(DeltaSeconds, EyeLocation, EyeForward);
	TickMirror(DeltaSeconds);



	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		Fear = HS->GetFear();
	}

	// воздух густеет вместе со страхом и временем на часах
	if (UWorld* W = GetWorld())
	{
		if (!Atmosphere.IsValid())
		{
			for (TActorIterator<AKvAtmosphere> It(W); It; ++It) { Atmosphere = *It; break; }
		}
		if (AKvAtmosphere* A = Atmosphere.Get())
		{
			const float ClockDread = FMath::Clamp((ClockMinutes - (23 * 60 + 47)) / 20.f, 0.f, 1.f);
			A->SetDread(FMath::Max(Fear * 0.85f, ClockDread));
		}
	}
}

void UKvStorySubsystem::TickClock(float DeltaSeconds)
{
	// Тиканье слышно всегда — оно и создаёт «квартирную» тишину. Играем
	// только когда игрок рядом с кухней, чтобы не тикало в голове всю игру.
	ClockTickAccum += DeltaSeconds;
	if (ClockTickAccum >= 1.0f)
	{
		ClockTickAccum = 0.f;
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			if (UWorld* W = GetWorld())
			{
				if (APlayerController* PC = W->GetFirstPlayerController())
				{
					if (APawn* P = PC->GetPawn())
					{
						// кухня: x 0..5 м, y 4.5..9 м
						const FVector L = P->GetActorLocation();
						const bool bNearKitchen = L.X > -100.f && L.X < 600.f && L.Y > 400.f && L.Y < 950.f;
						if (bNearKitchen) HS->PlayClockTick();
					}
				}
			}
		}
	}

	// Часы идут С САМОГО СТАРТА, а не только после кухни.
	//
	// Здесь стояло «if (!bClockJitter) return;», а bClockJitter
	// включается ровно в тот момент, когда часы уже сбиты на 23:67 —
	// то есть потолок. Значит тик, даже если бы считал верно, не сдвинул
	// бы ни одной цифры: 23:47 висело в углу неподвижно всю первую
	// половину игры, а «идут» начинало быть правдой только тогда, когда
	// идти уже некуда. Теперь часы ползут от 23:47 всё прохождение, а
	// кухонный осмотр «сбивает» их на 23:67 — и они упираются в предел.
	//
	// ЧАСЫ НЕ ШЛИ. RoundToInt(DeltaSeconds * 0.25f) при 60 fps — это
	// RoundToInt(0.004) = 0, при 30 — 0.008 → тоже 0. Накопление
	// округляется вниз в ноль КАЖДЫЙ кадр, и ClockMinutes не менялся ни
	// разу за всё прохождение: реплика «Они идут. Но не вперёд» была
	// ложью, а «23:67» висело мёртвой цифрой до финала.
	//
	// Считаем дробно и переносим целую минуту: 0.10 минуты в секунду —
	// одна минута за десять секунд. Невозможное «23:67» всё так же
	// упирается в потолок и не переваливает за час.
	// Пока игрок не подошёл к кухонным часам, время ползёт до 23:59 —
	// то есть остаётся нормальным. Невозможное «23:6x» появляется только
	// ПОСЛЕ того, как он увидел сбитые часы: иначе «23:67» перестало бы
	// быть зацепкой — оно бы и так натекало само через минуту.
	// «Вера»: часы пошли дальше — и тик не должен затирать это обратно.
	// Без этой строки SetClock/ClockMinutes = 23:68 из концовки жил бы
	// ровно один кадр, а следующий TickClock вернул бы 23:67.
	if (bClockFreed)
	{
		return;
	}
	const int32 Ceiling = (bSawClock || bClockJitter) ? (23 * 60 + 67) : (23 * 60 + 59);
	ClockMinAccum += DeltaSeconds * 0.10f;
	if (ClockMinAccum >= 1.f)
	{
		const int32 Step = FMath::FloorToInt(ClockMinAccum);
		ClockMinAccum -= static_cast<float>(Step);
		ClockMinutes = FMath::Min(ClockMinutes + Step, Ceiling);
	}
}

void UKvStorySubsystem::TickZoneTriggers(float DeltaSeconds, const FVector& PlayerLocation, const FVector& EyeLocation, const FVector& EyeForward)
{
	const FName Room = GetRoomAt(PlayerLocation);

	if (!bHallEntered && Room == TEXT("hall"))
	{
		bHallEntered = true;
		CompleteTask(TEXT("hall"));
		HallInTime = GetWorld()->GetTimeSeconds();
		EnterHallBeat();
	}

	if (!bKitchenEntered && Room == TEXT("kitchen"))
	{
		bKitchenEntered = true;
		EnterKitchenBeat();
	}

	// Реплику про спальню даём только ПОСЛЕ того, как герой очнулся: иначе она
	// перебивает вступление на первом же кадре (игрок спит в спальне).
	if (!bBedroomEntered && bWokeUp && Room == TEXT("bedroom"))
	{
		bBedroomEntered = true;
		EnterBedroomBeat();
	}

	// У глазка: фигура «приходит» через 4.2 секунды и подходит ближе
	if (!bLightsOff && !bRitualDone && IsLookingAtBedroomMirror(EyeLocation, EyeForward))
	{
		MirrorLookAccum += DeltaSeconds;
		if (MirrorLookAccum > 2.5f)
		{
			MirrorLookAccum = 0.f;
			if (bNoteRead)
			{
				ShowSubtitle(FText::FromString(TEXT("Зеркало ждёт темноты. Найди выключатель.")), 3.6f);
			}
			else
			{
				ShowSubtitle(FText::FromString(TEXT("В отражении — записка. Прочитай её.")), 3.6f);
			}
		}
	}
	else
	{
		MirrorLookAccum = FMath::Max(0.f, MirrorLookAccum - DeltaSeconds);
	}

	if (bPeepholeOpen && bKnocked && !bPeepholeArrived && GetWorld()->GetTimeSeconds() > PeepholeOpenTime + 4.2f)
	{
		bPeepholeArrived = true;
		if (Creature.IsValid())
		{
			// ПОКАЗ ЧЕРЕЗ AppearAt, А НЕ SetVisibleToPlayer(true).
			//
			// Раньше фигуру «парковали» на площадке ещё в момент стука
			// (AppearAt + SetVisibleToPlayer(false)). Пока игрок шёл к
			// двери, она невидимо прорастала из пола и копила PresenceTime —
			// а когда открывался глазок, SetVisibleToPlayer(true) просто
			// снимал флаг скрытности: фигура возникала сразу в полный рост,
			// без «прорастания», ради которого всё и было написано. Хуже:
			// при PresenceTime > 6 с она невидимо делала шаг к двери и
			// играла стингер В ПУСТУЮ ЛЕСТНИЦУ, ещё до того, как игрок
			// что-либо увидел.
			//
			// AppearAt сбрасывает ManifestAlpha и PresenceTime, поэтому
			// фигура появляется ровно в момент, когда её ждут, и снова
			// растёт из пола 1.1 секунды.
			const FTransform Spawn = StairwellSpawn();
			Creature->AppearAt(Spawn.GetLocation(), Spawn.GetRotator());
		}
		ShowSubtitle(KvText::FigureLine, 5.0f);
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->SetFear(0.85f);
			HS->PlayStinger();
		}
	}

	// если игрок далеко от зеркала, ритуальный взгляд сбрасывается
	if (bLightsOff && !bRitualDone && !IsLookingAtBedroomMirror(EyeLocation, EyeForward))
	{
		RitualGazeTime = FMath::Max(0.f, RitualGazeTime - DeltaSeconds * 0.5f);
	}
}

void UKvStorySubsystem::TickRitual(float DeltaSeconds, const FVector& EyeLocation, const FVector& EyeForward)
{
	// Ритуал — свет погас + взгляд в зеркало. Записка лишь подсказывает, но не
	// является жёстким условием: иначе игрок, не найдя её, застревает навсегда.
	if (!bLightsOff || bRitualDone) return;

	if (IsLookingAtBedroomMirror(EyeLocation, EyeForward))
	{
		RitualGazeTime += DeltaSeconds;
		if (RitualGazeTime > 1.15f)
		{
			TriggerRitual();
		}
	}
}

void UKvStorySubsystem::TickMirror(float DeltaSeconds)
{
	// Зеркало ищем один раз. StoryTag проставляется билдером квартиры
	// ещё до старта истории, поэтому здесь оно уже есть.
	if (!MirrorActor.IsValid())
	{
		if (!GetWorld()) return;
		// ИЩЕМ ПО StoryTag, А НЕ ПО ИМЕНИ.
		// Имя актора ставится через SetActorLabel под #if WITH_EDITOR —
		// в собранной игре его нет вообще. Тег KV_Mirror тоже не
		// проставляется: Prop() пишет только StoryTag. Такой поиск
		// работал бы в редакторе и молча не находил ничего в билде.
		for (TActorIterator<AKvInteractableActor> It(GetWorld()); It; ++It)
		{
			AKvInteractableActor* A = *It;
			if (A && A->StoryTag == TEXT("mirror_bed"))
			{
				MirrorActor = A;
				break;
			}
		}
		if (!MirrorActor.IsValid()) return;
	}

	// Насколько зеркало «не в порядке»:
	// до записки оно остаётся собой — иначе в спокойной спальне уже
	// что-то не так, и нарастание пропадает.
	float Target = 0.f;
	if (bNoteRead)
	{
		// Записка прочитана: стекло начинает темнеть.
		float H = 0.f;
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			H = FMath::Clamp(HS->GetFear(), 0.f, 1.f);
		}
		Target = FMath::Clamp(0.25f + H * 0.55f, 0.f, 0.85f);
	}
	if (bLightsOff)
	{
		// Свет погас: в темноте зеркало чернеет до предела.
		Target = 1.f;
	}
	if (bRitualDone)
	{
		Target = 1.f;
	}

	MirrorDread = FMath::FInterpTo(MirrorDread, Target, DeltaSeconds, 1.2f);
	UpdateMirrorMaterial();
}

void UKvStorySubsystem::UpdateMirrorMaterial()
{
	if (!MirrorActor.IsValid()) return;

	// Компонент ищем один раз: обход компонентов актора каждый кадр —
	// это лишняя работа в кадре, где и без того хватает.
	UMeshComponent* Mesh = MirrorMesh.Get();
	if (!Mesh)
	{
		Mesh = MirrorActor->FindComponentByClass<UMeshComponent>();
		if (!Mesh) return;
		MirrorMesh = Mesh;
	}

	// СВОЙ МАТЕРИАЛ ДЛЯ ЗЕРКАЛА СПАЛЬНИ — ВСЕГДА.
	//
	// Раньше здесь стояло «Cast<UMaterialInstanceDynamic>(GetMaterial(0));
	// if (!MID) { создать копию }». Но палитровый материал УЖЕ является
	// MID (его собирает MakeDynamic и кладёт в GCache) — значит Cast
	// срабатывал всегда, ветка «создать свою копию» была мёртвой, и
	// зеркало спальни перекрашивало ОБЩИЙ материал палитры Mirror.
	// Пока зеркало было одно, это было незаметно. С тремя зеркалами
	// (спальня, коридор, ванная) «портится» сразу всё — а по сюжету
	// сбивается именно то, в которое смотрят.
	UMaterialInstanceDynamic* MID = MirrorMID.Get();
	if (!MID)
	{
		if (UMaterialInterface* Base = Mesh->GetMaterial(0))
		{
			MID = UMaterialInstanceDynamic::Create(Base, this);
			if (MID)
			{
				Mesh->SetMaterial(0, MID);
				MirrorMID = MID;
			}
		}
	}
	if (!MID) return;

	// От холодного стекла (0.10, 0.12, 0.14) к чёрной воде, в которую
	// не видно ничего, кроме собственного отражения-дыры.
	const FLinearColor Cold(0.10f, 0.12f, 0.14f);
	const FLinearColor Deep(0.020f, 0.022f, 0.026f);
	const FLinearColor C = FMath::Lerp(Cold, Deep, MirrorDread);
	MID->SetVectorParameterValue(FName("Color"), C);
	MID->SetVectorParameterValue(FName("BaseColor"), C);

	// ЗЕРКАЛО ЦЕЛОЕ — ОТРАЖАЕТ. ЗЕРКАЛО СБИТОЕ — МУТНЕЕТ.
	// До записки стекло холодное и гладкое (Roughness 0.07): в нём
	// видно комнату, и это обычное зеркало. По мере нарастания
	// MirrorDread шероховатость растёт до 0.85 — отражение расплывается
	// в тёмное пятно. Это не просто «стало темнее»: именно отражение
	// перестаёт быть отражающим, а это ровно то, чего ждёт игрок у
	// зеркала, в котором «стоит не ты». Металличность при этом почти
	// не трогаем — иначе поверхность начала бы светиться серым.
	const float Rough = FMath::Lerp(0.07f, 0.85f, MirrorDread);
	MID->SetScalarParameterValue(FName("Roughness"), Rough);
	MID->SetScalarParameterValue(FName("Metallic"), FMath::Lerp(0.92f, 0.35f, MirrorDread));
}

bool UKvStorySubsystem::IsLookingAtBedroomMirror(const FVector& EyeLocation, const FVector& EyeForward) const
{
	// Совпадает с веб-срезом: 3.4 м, не уже конуса ~0.93
	const FVector Mirror(6.09f * 100.f, 10.30f * 100.f, 1.55f * 100.f); // м -> см (зеркало на глухой стене)
	const FVector To = Mirror - EyeLocation;
	if (To.Size() > 340.f) return false;
	return FVector::DotProduct(To.GetSafeNormal(), EyeForward) > 0.93f;
}

FName UKvStorySubsystem::GetRoomAt(const FVector& Location) const
{
	// Объёмы комнат, если расставлены в уровне, точнее жёсткой таблицы.
	//
	// Берём НАИМЕНЬШИЙ подходящий объём, а не первый попавшийся: порядок
	// TActorIterator не определён, и если дизайнер поставит объём коридора
	// внахлёст со спальней, комната определялась бы случайно — в одной
	// загрузке спальней, в другой коридором. Сейчас объёмы не пересекаются,
	// но правило должно быть устойчивым, а не зависеть от везения.
	if (UWorld* W = GetWorld())
	{
		AKvRoomVolume* Best = nullptr;
		float BestVol = TNumericLimits<float>::Max();
		for (TActorIterator<AKvRoomVolume> It(W); It; ++It)
		{
			if (!It->ContainsPoint(Location)) continue;
			const float Vol = It->Bounds ? It->Bounds->GetScaledBoxExtent().GetAbsMax() : 0.f;
			if (Vol < BestVol) { BestVol = Vol; Best = *It; }
		}
		if (Best) return Best->RoomId;
	}

	// Планировка та же, что в веб-срезе (метры -> сантиметры).
	const float X = Location.X / 100.f;
	const float Y = Location.Y / 100.f;

	if (X >= 0.f && X <= 5.f && Y >= 0.f && Y <= 4.5f) return TEXT("living");
	if (X >= 0.f && X <= 2.f && Y > 4.5f && Y <= 13.5f) return TEXT("hall");
	if (X >= 2.f && X <= 6.f && Y > 4.5f && Y <= 9.5f) return TEXT("kitchen");
	if (X >= 2.f && X <= 6.2f && Y > 9.5f && Y <= 13.5f) return TEXT("bedroom");
	if (X >= -2.6f && X < 0.f && Y >= 6.f && Y <= 9.6f) return TEXT("bath");
	if (X >= -2.6f && X < 0.f && Y > 9.6f && Y <= 12.6f) return TEXT("storage");
	if (X >= -1.5f && X <= 3.5f && Y > 13.5f) return TEXT("stair");
	return TEXT("unknown");
}

void UKvStorySubsystem::EnterHallBeat()
{
	SetCurrentChapter(EKvChapter::FirstKnock);

	GetWorld()->GetTimerManager().SetTimer(HallFigureTimer, [this]()
	{
		ShowSubtitle(FText::FromString(TEXT("В конце коридора кто-то стоял. Ростом под два метра.")), 5.0f);
		if (Creature.IsValid())
		{
			Creature->AppearAt(FVector(100.f, 520.f, 0.f), FRotator(0.f, 90.f, 0.f));
			GetWorld()->GetTimerManager().SetTimer(FigureHideTimer, [this]() { if (Creature.IsValid()) Creature->Vanish(); }, 2.6f, false);
		}
	}, 9.0f, false);
}

void UKvStorySubsystem::EnterKitchenBeat()
{
	ShowSubtitle(FText::FromString(TEXT("Кухня. Кто-то оставил на столе две чашки.")), 4.6f);
}

void UKvStorySubsystem::EnterBedroomBeat()
{
	// Задачу «Найти зеркало» здесь НЕ закрываем: она закрывается только
	// реальным взаимодействием с зеркалом. Иначе она гасилась просто за то,
	// что игрок стоит в спальне, — ещё до того, как он вообще посмотрел.
	ShowSubtitle(FText::FromString(TEXT("Спальня Веры. Здесь всё осталось как было.")), 4.6f);
}

void UKvStorySubsystem::HandleInteraction(FName StoryTag, AKvCharacter* Who)
{
	if (!Who) return;

	if (StoryTag == TEXT("clock_kitchen"))
	{
		ShowSubtitle(KvText::ClockWrong, 5.4f);
		SetClock(23 * 60 + 67, true);
		bClockJitter = true;
		bSawClock = true;
		CompleteTask(TEXT("clock"));
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>()) HS->PlayClockTick();

		if (!bKnocked)
		{
			GetWorld()->GetTimerManager().SetTimer(KnockDelayTimer, [this]() { DoKnock(); }, 4.0f, false);
		}
		return;
	}

	if (StoryTag == TEXT("note"))
	{
		if (!bNoteRead)
		{
			bNoteRead = true;
			ShowSubtitle(KvText::NoteLine, 6.0f, true);
			AddTask(TEXT("lights"), FText::FromString(TEXT("Выключатель — в коридоре, у входной двери")));
			AddTask(TEXT("mirror2"), FText::FromString(TEXT("Закрыть дверь спальни и смотреть в зеркало")));
		}
		return;
	}

	if (StoryTag == TEXT("mirror_bed"))
	{
		CompleteTask(TEXT("mirror"));

		if (!bNoteRead)
		{
			// Первый раз зеркало показывает записку: читаем здесь же, одним действием.
			// Два отдельных пропа в одной точке — это лотерея для прицела.
			bNoteRead = true;
			ShowSubtitle(KvText::NoteLine, 5.4f, true);
			AddTask(TEXT("lights"), FText::FromString(TEXT("Выключатель — в коридоре, у входной двери")));
			AddTask(TEXT("mirror2"), FText::FromString(TEXT("Закрыть дверь спальни и смотреть в зеркало")));
			ShowToast(FText::FromString(TEXT("Записка прочитана")));

			// Шелест листа. Без него записка читалась в тишине: текст
			// появлялся сам, будто бумага развернулась без участия рук.
			if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->PlayPaperRustle(Who->GetActorLocation());
			}

			// вторая реплика — после первой, иначе она мгновенно перетрёт её
			GetWorld()->GetTimerManager().SetTimer(MirrorLineTimer, [this]()
			{
				ShowSubtitle(KvText::MirrorLine, 4.4f);
			}, 5.6f, false);
		}
		else if (!bLightsOff)
		{
			ShowSubtitle(FText::FromString(TEXT("Зеркало ждёт темноты. Выключатель — в коридоре.")), 4.0f);
		}
		else
		{
			ShowSubtitle(FText::FromString(TEXT("Смотри в зеркало. Не отводи взгляд.")), 3.6f);
		}
		return;
	}

	if (StoryTag == TEXT("mirror_hall"))
	{
		// Коридорное зеркало — не «ещё одна реплика», а маленький спектакль:
		// в веб-прототипе оно поднимает страх на 0.3 и на 2.4 с показывает
		// в стекле фигуру, стоящую у тебя за спиной. Пока зеркала не
		// существовало, это была мёртвая строка — теперь она играет.
		if (!bHallMirrorSeen)
		{
			bHallMirrorSeen = true;
			ShowSubtitle(FText::FromString(TEXT("Ты видишь себя. И ещё кого-то за спиной.")), 4.2f, true);
			if (Creature.IsValid())
			{
				// «За спиной»: игрок стоит у стены X=0 лицом в -X,
				// значит спина к нему — со стороны X=2. Ставим фигуру
				// у той стены, лицом к игроку же.
				//
				// Фигура — один актор на всю игру, и если она ждала на
				// площадке для глазка, этот показ её уведёт. Показ в
				// глазок умеет возвращать её обратно (см. TickZoneTriggers),
				// так что здесь никакой дополнительной защиты не нужно:
				// реплика и страх срабатывают в любом случае, а глазок
				// всё равно увидит фигуру там, где надо.
				Creature->AppearAt(FVector(165.f, 820.f, 0.f), FRotator(0.f, 180.f, 0.f));
				GetWorld()->GetTimerManager().SetTimer(FigureHideTimer, [this]() { if (Creature.IsValid()) Creature->Vanish(); }, 2.4f, false);
			}
			if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->SetFear(FMath::Min(1.f, HS->GetFear() + 0.3f));
			}
		}
		else
		{
			ShowSubtitle(FText::FromString(TEXT("Ты видишь себя. Только себя.")), 3.4f, true);
		}
		return;
	}

	if (StoryTag == TEXT("mirror_bath"))
	{
		// В ванной зеркало отвечает не картинкой, а запахом/теплом: «вода
		// ещё тёплая». В вебе это +0.2 страха. Здесь — реплика и лёгкий
		// подъём страха один раз, дальше просто текст.
		if (!bBathMirrorSeen)
		{
			bBathMirrorSeen = true;
			if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
			{
				HS->SetFear(FMath::Min(1.f, HS->GetFear() + 0.2f));
			}
			ShowSubtitle(FText::FromString(TEXT("Вода в ванной ещё тёплая. Кто-то уходил.")), 4.4f, true);
		}
		else
		{
			ShowSubtitle(FText::FromString(TEXT("Вода уже остыла.")), 3.2f);
		}
		return;
	}

	if (StoryTag == TEXT("light_bedroom"))
	{
		DoLightsOff();
		return;
	}

	if (StoryTag == TEXT("door_bedroom"))
	{
		// состояние двери спрашиваем у неё самой, а не угадываем
		bool bClosed = true;
		if (UWorld* W = GetWorld())
		{
			for (TActorIterator<AKvDoorActor> It(W); It; ++It)
			{
				if (It->StoryTag == TEXT("door_bedroom")) { bClosed = !It->IsOpen(); break; }
			}
		}
		bBedroomDoorClosed = bClosed;
		if (bClosed) CompleteTask(TEXT("mirror2"));
		ShowSubtitle(bClosed
			? FText::FromString(TEXT("Дверь закрыта. В квартире стало тише."))
			: FText::FromString(TEXT("Дверь снова открыта.")), 3.4f);
		return;
	}

	if (StoryTag == TEXT("door_entrance") || StoryTag == TEXT("entrance"))
	{
		ShowToast(FText::FromString(TEXT("Дверь не поддаётся")));
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->PlayDoorRattle(Who->GetActorLocation());

			// КАЖДАЯ ПОПЫТКА ДАЁТ ВСЁ МЕНЬШЕ.
			// Раньше здесь было +0.15 без ограничения: шесть подёргиваний
			// ручки поднимали страх с 0.12 до единицы. А концовка Vera
			// требует именно страх > 0.9 — то есть самый выгодный путь
			// к «хорошей» концовке состоял в том, чтобы шесть раз
			// подёргать запертую дверь. Страх обесценивался: он
			// набирался не пережитым, а спамом E.
			//
			// Теперь вклад падает вдвое с каждой попыткой: 0.15, 0.075,
			// 0.037... Сумма за бесконечность — 0.30. Дверь остаётся
			// источником тревоги, но через неё не пройти к финалу.
			const float Gain = 0.15f * FMath::Pow(0.5f, static_cast<float>(EntranceTryCount));
			EntranceTryCount = FMath::Min(EntranceTryCount + 1, 8);
			HS->SetFear(FMath::Min(1.f, HS->GetFear() + Gain));
		}
		return;
	}

	if (StoryTag == TEXT("peephole"))
	{
		// сама логика — в AKvPeepholeActor, здесь только сюжетные следствия
		return;
	}

	// Двери без сюжетной нагрузки: просто открываются и закрываются.
	// Тег обязан быть в списке, иначе он провалится в общий обработчик ниже.
	if (StoryTag == TEXT("door_living") || StoryTag == TEXT("door_storage")
		|| StoryTag == TEXT("door_bath") || StoryTag == TEXT("door_kitchen"))
	{
		return;
	}

	if (StoryTag == TEXT("switch"))
	{
		// Замок сюжета: ритуал возможен ТОЛЬКО в темноте (см. TickRitual).
		// Если выключатель просто переключался туда-обратно, игрок случайно
		// включал свет и застревал: сюжет уже прошёл выключатель, а вернуться
		// к темноте и не догадаться. Поэтому после первого выключения выключатель
		// больше не включает свет — только напоминает, что делать дальше.
		if (bLightsOff)
		{
			ShowSubtitle(FText::FromString(TEXT("Щелчок сухой и мёртвый. Свет не вернётся. Смотри в зеркало.")), 4.0f);
			// Текст говорит «щелчок», а щелчка не было: поводок выключателя
			// щёлкал только на первое погасание. Игрок нажимает — тишина,
			// и реплика про щелчок висит на пустом месте.
			if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
			{
				if (Who) HS->PlaySwitchClick(Who->GetActorLocation());
			}
		}
		else
		{
			DoLightsOff();
		}
		CompleteTask(TEXT("lights"));
		return;
	}
}

void UKvStorySubsystem::TriggerKnockSequence()
{
	// Публичная точка входа для Blueprint/консоли: тот же стук, что по сюжету.
	DoKnock();
}

void UKvStorySubsystem::DoKnock()
{
	if (bKnocked) return;
	bKnocked = true;
	SetCurrentChapter(EKvChapter::FirstKnock);

	ShowSubtitle(KvText::KnockLine, 5.0f);
	CompleteTask(TEXT("knock"));
	AddTask(TEXT("peep"), FText::FromString(TEXT("Посмотреть в глазок")));

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayKnock(FVector(95.f, 1350.f, 110.f), 3, 1.f);
		HS->SetFear(0.45f);
	}

	// второй стук и ручка
	GetWorld()->GetTimerManager().SetTimer(KnockTimerA, [this]()
	{
		ShowSubtitle(FText::FromString(TEXT("Ещё раз. Дважды.")), 3.2f);
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->PlayKnock(FVector(95.f, 1350.f, 110.f), 2, 0.8f);
		}
	}, 2.6f, false);

	GetWorld()->GetTimerManager().SetTimer(KnockTimerB, [this]()
	{
		ShowSubtitle(FText::FromString(TEXT("Кто-то тронул ручку двери снаружи.")), 4.2f);
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->SetFear(0.7f);
		}

		// Свет в щели: по ту сторону кто-то стоит. Сначала вспыхивает,
		// через секунду гаснет — шаги удаляются. Это и есть SetDoorGapGlow,
		// который до сих пор был пустой заглушкой.
		SetDoorGapGlow(1.f);
		GetWorld()->GetTimerManager().SetTimer(DoorGapTimer, [this]()
		{
			SetDoorGapGlow(0.f);
		}, 2.4f, false);
	}, 6.2f, false);

	if (Creature.IsValid())
	{
		// НЕ AppearAt: см. комментарий у bPeepholeArrived. Скрытая, но
		// «проявленная» фигура тикает, растёт и делает шаг — то есть
		// разыгрывает свой выход, пока её никто не видит.
		Creature->Vanish();
	}
}

FTransform UKvStorySubsystem::StairwellSpawn() const
{
	// точка на площадке перед входной дверью (та же, что в глазке)
	return FTransform(FRotator(0.f, 180.f, 0.f), FVector(100.f, 1560.f, 0.f));
}

void UKvStorySubsystem::OpenPeephole()
{
	if (bPeepholeOpen) return;
	bPeepholeOpen = true;
	bLookedThroughPeephole = true;
	PeepholeOpenTime = GetWorld()->GetTimeSeconds();
	SetCurrentChapter(EKvChapter::Peephole);
	CompleteTask(TEXT("peep"));

	ShowSubtitle(KvText::PeepholeLine, 4.6f);
}

void UKvStorySubsystem::ClosePeephole()
{
	if (!bPeepholeOpen) return;
	bPeepholeOpen = false;

	if (bKnocked)
	{
		ShowSubtitle(FText::FromString(TEXT("Ты закрываешь глазок. Нужно сделать то, что написано в записке.")), 5.2f);
	}

	// фигура исчезает с площадки, если ещё стоит
	if (Creature.IsValid()) Creature->Vanish();

	if (!bNoteRead)
	{
		GetWorld()->GetTimerManager().SetTimer(NoteSpawnTimer, [this]() { SpawnNoteOnMirror(); }, 2.2f, false);
	}
}

void UKvStorySubsystem::SpawnNoteOnMirror()
{
	if (bNoteRead) return;

	ShowToast(FText::FromString(TEXT("На зеркале — записка")));
	AddTask(TEXT("mirror"), FText::FromString(TEXT("Подойти к зеркалу в спальне")));

	// Сам листок. Раньше сюжет объявлял записку только тостом и задачей:
	// игрок приходил к зеркалу, а там ничего нового не появлялось. Теперь
	// на стекле лежит светлый прямоугольник 30x22 см — видно, что читать.
	if (UWorld* W = GetWorld())
	{
		if (!NoteActor.IsValid())
		{
			// Чуть впереди стекла (зеркало на X=6.09) и СМЕЩЁН ВБОК от центра:
			// точка взаимодействия висит ровно в середине зеркала, и листок
			// ровно там закрывал бы её своим силуэтом.
			const FVector Loc(6.02f * 100.f, 10.08f * 100.f, 1.62f * 100.f);
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

			AStaticMeshActor* Note = W->SpawnActor<AStaticMeshActor>(AStaticMeshActor::StaticClass(), Loc, FRotator::ZeroRotator, Params);
			if (Note)
			{
				if (UStaticMeshComponent* C = Note->GetStaticMeshComponent())
				{
					C->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
					C->SetMobility(EComponentMobility::Movable);
					C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
					// Бумага: светлее всего в комнате, чтобы глаз цеплялся сразу.
					if (UMaterialInterface* Hdmi = UKvProcMaterials::Get(EKvPalette::Ceiling))
					{
						C->SetMaterial(0, Hdmi);
					}
				}
				Note->SetActorScale3D(FVector(0.012f, 0.30f, 0.22f));   // 1.2 x 30 x 22 см
				Note->SetActorRotation(FRotator(0.f, 0.f, -4.f));       // криво наклеена — как настоящее
				NoteActor = Note;
			}
		}
	}

	if (Creature.IsValid()) Creature->Vanish();
}

bool UKvStorySubsystem::HasTask(FName Id) const
{
	for (const FKvTask& T : Tasks)
	{
		if (T.Id == Id) return true;
	}
	return false;
}

void UKvStorySubsystem::AddTask(FName Id, const FText& Text)
{
	for (const FKvTask& T : Tasks)
	{
		if (T.Id == Id) return;
	}
	FKvTask Task(Id, Text);
	Tasks.Add(Task);
	OnTaskChanged.Broadcast(Id, false);
}

void UKvStorySubsystem::CompleteTask(FName Id)
{
	for (FKvTask& T : Tasks)
	{
		if (T.Id == Id && !T.bDone)
		{
			T.bDone = true;
			OnTaskChanged.Broadcast(Id, true);
			return;
		}
	}
}

void UKvStorySubsystem::SetClock(int32 Minutes, bool bJitter)
{
	ClockMinutes = FMath::Clamp(Minutes, 0, 23 * 60 + 67);  // 23:67 — предел этого дома
	bClockJitter = bJitter;
	OnChapterChanged.Broadcast(Chapter, ClockMinutes);
}

FText UKvStorySubsystem::GetClockText() const
{
	// «23:67»: час стоит, минуты ушли за шестьдесят. Обычное деление тут не годится —
	// 23:67 в минутах это 1447, и оно дало бы «24:07», а нужно именно невозможное время.
	int32 H = 23;
	int32 M = ClockMinutes - 23 * 60;
	if (M < 0)
	{
		H = ClockMinutes / 60;
		M = ClockMinutes % 60;
	}
	return FText::FromString(FString::Printf(TEXT("%02d:%02d"), H, M));
}

void UKvStorySubsystem::ShowSubtitle(const FText& Text, float Duration, bool bItalic)
{
	OnSubtitle.Broadcast(Text);

	if (UWorld* W = GetWorld())
	{
		if (AKvPlayerController* PC = Cast<AKvPlayerController>(W->GetFirstPlayerController()))
		{
			if (AKvHud* H = PC->GetKvHud())
			{
				H->ShowSubtitle(Text, Duration, bItalic);
			}
		}
	}
}

void UKvStorySubsystem::ShowToast(const FText& Text)
{
	if (UWorld* W = GetWorld())
	{
		if (AKvPlayerController* PC = Cast<AKvPlayerController>(W->GetFirstPlayerController()))
		{
			if (AKvHud* H = PC->GetKvHud())
			{
				H->ShowToast(Text);
			}
		}
	}
}

void UKvStorySubsystem::SetCurrentChapter(EKvChapter NewChapter)
{
	if (NewChapter == Chapter) return;
	Chapter = NewChapter;
	OnChapterChanged.Broadcast(Chapter, ClockMinutes);
}

void UKvStorySubsystem::ToggleJournal()
{
	const bool bWillOpen = !bJournalOpen;
	SetJournalOpen(bWillOpen);

	// Звук только на открытие. На закрытии он был бы лишним шумом:
	// игрок уже прочитал, что хотел, и убирает панель — щёлкать
	// в этот момент нечего.
	if (bWillOpen)
	{
		if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
		{
			HS->PlayJournalOpen();
		}
	}
}

void UKvStorySubsystem::SetJournalOpen(bool bOpen)
{
	bJournalOpen = bOpen;
}

AKvCharacter* UKvStorySubsystem::GetPlayerCharacter() const
{
	return const_cast<AKvCharacter*>(PlayerCharacter.Get());
}

void UKvStorySubsystem::ShowHudPrompt(const FText& Text)
{
	HudPrompt = Text;
	if (AKvPlayerController* PC = GetWorld() ? Cast<AKvPlayerController>(GetWorld()->GetFirstPlayerController()) : nullptr)
	{
		if (AKvHud* H = PC->GetKvHud()) H->SetPrompt(Text);
	}
}

void UKvStorySubsystem::ClearHudPrompt()
{
	ShowHudPrompt(FText::GetEmpty());
}

void UKvStorySubsystem::SetDoorGapGlow(float Alpha)
{
	const float A = FMath::Clamp(Alpha, 0.f, 1.f);

	// Ничего не изменилось — не трогаем сцену. Функцию могут звать из Tick.
	if (FMath::IsNearlyEqual(A, DoorGapGlow, 0.01f)) return;
	DoorGapGlow = A;

	UWorld* W = GetWorld();
	if (!W) return;

	// Лампа создаётся один раз и потом только меняет яркость: спавн
	// актора каждый кадр был бы убийством производительности.
	if (!DoorGapActor)
	{
		FActorSpawnParameters P;
		P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
		// Щель входной двери: порог на Y≈0.02, немного ниже уровня глаз.
		DoorGapActor = W->SpawnActor<AActor>(AActor::StaticClass(),
			FVector(-330.f, 25.f, 12.f), FRotator::ZeroRotator, P);
		if (DoorGapActor)
		{
			UPointLightComponent* L = NewObject<UPointLightComponent>(DoorGapActor, TEXT("DoorGapLight"));
			L->SetupAttachment(DoorGapActor->GetRootComponent());
			L->RegisterComponent();
			L->SetIntensity(0.f);
			L->SetAttenuationRadius(220.f);
			L->SetLightColor(FLinearColor(1.f, 0.82f, 0.55f));   // лампа в подъезде
			L->SetCastShadows(false);                             // свет из-под двери
			L->SetMobility(EComponentMobility::Movable);
			DoorGapLight = L;

			DoorGapActor->SetActorHiddenInGame(true);             // сам актор не рисуется
		}
	}

	if (DoorGapLight)
	{
		// 0 — потушено, 1 — по ту сторону стоит кто-то с лампой
		DoorGapLight->SetIntensity(A * 900.f);
		DoorGapLight->SetVisibility(A > 0.01f);
	}
}

void UKvStorySubsystem::OnRitualNoteRead()
{
	if (bNoteRead) return;
	bNoteRead = true;
	ShowSubtitle(KvText::NoteLine, 6.0f, true);
}

void UKvStorySubsystem::DoLightsOff()
{
	if (bLightsOff) return;
	bLightsOff = true;

	// ГЛАВА «ЗЕРКАЛО» НАЧИНАЕТСЯ ЗДЕСЬ.
	//
	// Раньше SetCurrentChapter(Mirror) стоял в TriggerRitual — а он
	// в ТОМ ЖЕ КАДРЕ вызывает ChooseEndingAndFinish, который ставит
	// Finale. То есть Mirror перезаписывался на Finale ещё до первого
	// кадра: карточка «Глава четвёртая / Зеркало» не показывалась
	// никогда, а выдох главы (HandleChapterChanged) звучал дважды
	// подряд — под Зеркало и через миллисекунды под 23:67.
	//
	// Настоящее начало этого акта — свет гаснет. С этого момента
	// остаётся один шаг: закрыть дверь и смотреть в зеркало.
	SetCurrentChapter(EKvChapter::Mirror);

	// темнота должна быть темнотой: гасим тёплые лампы, оставляя лунный свет
	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AKvFlickerLight> It(W); It; ++It)
		{
			const float Temp = It->Light ? It->Light->Temperature : 2700.f;
			if (Temp < 6000.f)
			{
				It->Blackout();
			}
		}
	}
	if (!HasTask(TEXT("lights")))
	{
		AddTask(TEXT("lights"), FText::FromString(TEXT("Смотреть в зеркало в темноте")));
	}
	CompleteTask(TEXT("lights"));
	ShowToast(FText::FromString(TEXT("Свет погас")));
	ShowSubtitle(FText::FromString(TEXT("Ты гасишь свет. Дом становится другим.")), 5.0f);

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->SetFear(FMath::Max(HS->GetFear(), 0.6f));
		HS->PlayBreath();
		// Щелчок выключателя и выдох дома. Без этого поворотный момент
		// сюжета проходил в полной тишине: свет гас, а слух не получал
		// ничего — мозг ждёт щелчка, его отсутствие читается как баг.
		if (PlayerCharacter.IsValid())
		{
			HS->PlayLightsOut(PlayerCharacter->GetActorLocation());
		}
	}

	if (!bBedroomDoorClosed)
	{
		GetWorld()->GetTimerManager().SetTimer(DoorWarnTimer, [this]()
		{
			ShowSubtitle(FText::FromString(TEXT("Дверь в спальню ещё открыта.")), 4.0f);
		}, 3.4f, false);
	}
}

void UKvStorySubsystem::DoLightsOn()
{
	if (!bLightsOff) return;
	bLightsOff = false;

	if (UWorld* W = GetWorld())
	{
		for (TActorIterator<AKvFlickerLight> It(W); It; ++It)
		{
			const float Temp = It->Light ? It->Light->Temperature : 2700.f;
			if (Temp < 6000.f)
			{
				It->RestoreBrightness();
			}
		}
	}
	ShowToast(FText::FromString(TEXT("Свет снова включён")));
	RitualGazeTime = 0.f;

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->SetFear(FMath::Max(0.f, HS->GetFear() - 0.2f));
	}
}

void UKvStorySubsystem::TriggerRitual()
{
	if (bRitualDone) return;
	bRitualDone = true;
	// Глава Mirror уже поставлена в DoLightsOff (см. комментарий там).
	// Здесь её ставить нельзя: ChooseEndingAndFinish ниже в этом же кадре
	// переводит в Finale, и Mirror не успел бы показаться ни на кадр.
	ShowSubtitle(FText::FromString(TEXT("В зеркале стоит не ты.")), 4.0f);

	if (UKvHorrorSubsystem* HS = GetWorld()->GetSubsystem<UKvHorrorSubsystem>())
	{
		HS->PlayStinger();
		HS->PlayChildHum();
		HS->SetFear(1.f);
	}

	// фигура входит в комнату — за спиной игрока
	if (Creature.IsValid())
	{
		Creature->AppearAt(FVector(260.f, 1080.f, 0.f), FRotator(0.f, 0.f, 0.f));
	}

	if (PlayerCharacter.IsValid())
	{
		PlayerCharacter->StartFinalFall();
	}

	ChooseEndingAndFinish();
}

void UKvStorySubsystem::ChooseEndingAndFinish()
{
	SetCurrentChapter(EKvChapter::Finale);
	const bool bClosedDoor = bBedroomDoorClosed;

	// КОНЦОВКА «ВЕРА» БЫЛА НЕДОСТИЖИМА ПОСЛЕ ФИКСА СТРАХА.
	//
	// В старой логике «Вера» = закрытая дверь + страх > 0.9. Раньше это
	// условие не срабатывало НИКОГДА (сюжетный Fear отставал на кадр),
	// и всё сводилось к «Петле». Починили чтение страха — и получилось
	// хуже: TriggerRitual вызывает PlayStinger (SetFear(1.f)) и
	// PlayChildHum (+0.25) прямо перед этим выбором, то есть к моменту
	// сравнения страх ВСЕГДА 1.0. «Вера» стала единственной закрытой-
	// дверной концовкой, а «Петля» — мёртвой веткой, которую невозможно
	// увидеть за всю игру. Одна концовка просто переехала в другую.
	//
	// Страх — не выбор игрока: его выставляет сам сюжет. Поэтому и
	// различать концовки должен ПОСТУПОК. В прототипе (веб-срез) финалы
	// делились именно так: «Петля» — если игрок прошёл всё внимательно
	// (смотрел на часы, посмотрел в глазок после стука); «Темнота» —
	// если нет. Здесь то же самое: «Вера» — правильный ритуал целиком
	// (прочитал записку, закрыл дверь), «Петля» — закрыл дверь, но
	// записку не читал (пришёл к зеркалу «на ощупь»), «Темнота» — дверь
	// оставил открытой.
	//
	// bNoteRead ставится только реальным прочтением записки (оба пути:
	// проп «note» и первое взаимодействие с зеркалом), а также
	// OnRitualNoteRead — так что «на ощупь» действительно на ощупь.
	if (bClosedDoor && bNoteRead) Ending = EKvEnding::Vera;
	else if (bClosedDoor) Ending = EKvEnding::Loop;
	else Ending = EKvEnding::Dark;

	// «В ПЕРВЫЙ РАЗ ЗА ВОСЕМЬ ЛЕТ ОНИ ИДУТ ДАЛЬШЕ» — ЭТО ДОЛЖНО БЫТЬ ПРАВДОЙ.
	// Карточка «Веры» обещает: «Часы показывают 23:68». А часы в игре
	// заперты на 23:67 — SetClock жёстко режет по этому пределу, и
	// TickClock тоже. То есть финальный текст говорил о том, чего в
	// состоянии мира не происходило: за всеми восемью годами стояло
	// «23:67», и после «хорошей» концовки оно оставалось «23:67».
	// Ставим невозможное время ВПЕРЁД — ровно на одну минуту, ту самую,
	// которую дом не давал пройти. GetClockText умеет показать 23:68
	// (час фиксирован, минуты — остаток), так что всё сходится.
	if (Ending == EKvEnding::Vera)
	{
		ClockMinutes = 23 * 60 + 68;
		bClockJitter = false;
		bClockFreed = true;
	}

	UWorld* W = GetWorld();
	if (!W) return;

	W->GetTimerManager().SetTimer(EndingDelayTimer, [this]()
	{
		OnEndingReached.Broadcast(Ending);
	}, 3.2f, false);
}


