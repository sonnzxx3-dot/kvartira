#include "Subsystems/KvHorrorSubsystem.h"

#include "Components/AudioComponent.h"
#include "Kismet/GameplayStatics.h"
#include "Sound/SoundBase.h"
#include "Sound/SoundWave.h"
#include "Engine/World.h"
#include "Math/RandomStream.h"
#include "TimerManager.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Core/KvCharacter.h"
#include "Subsystems/KvStorySubsystem.h"


// ============================================================================
//  ПРОЦЕДУРНЫЙ ЗВУК
//  Проект обязан звучать без единого ассета в Content/Audio. Раньше все
//  кью были nullptr, и каждая функция выходила первой строкой:
//    if (!KnockCue) return;
//  То есть в игре стояла полная тишина — ни стука, ни шагов, ни тиканья.
//  Теперь звук синтезируется в PCM-буфер и играется как USoundWave.
// ============================================================================
USoundBase* UKvHorrorSubsystem::MakeProceduralSound(int32 Kind)
{
	if (const TObjectPtr<USoundBase>* Found = ProceduralCache.Find(Kind))
	{
		return Found->Get();
	}

	// Частота дискретизации и длительность зависят от типа звука.
	int32 SampleRate = 44100;
	float Duration = 0.25f;
	switch (Kind)
	{
	case 0: Duration = 0.28f; break;  // стук
	case 1: Duration = 0.55f; break;  // скрип
	case 2: Duration = 0.14f; break;  // шаг
	case 3: Duration = 1.60f; break;  // стингер
	case 4: Duration = 0.09f; break;  // тиканье
	case 5: Duration = 0.85f; break;  // шёпот
	case 6: Duration = 1.35f; break;  // детский гул
	case 7: Duration = 1.10f; break;  // дыхание
	case 8: Duration = 1.20f; break;  // луп сердцебиения
	case 9: Duration = 4.00f; break;  // луп дыхания
	case 10: Duration = 6.00f; break; // фоновый гул дома (луп)
	case 11: Duration = 0.16f; break; // щелчок выключателя
	case 12: Duration = 2.20f; break; // «вздох дома»: свет умирает
	case 13: Duration = 0.55f; break; // шелест бумаги (записка)
	case 14: Duration = 0.18f; break; // журнал: короткий шорох панели
	case 15: Duration = 0.70f; break; // тело оседает на пол
	case 16: Duration = 4.20f; break; // финальный тон под карточкой концовки
	case 17: Duration = 1.60f; break; // тихий выдох под титром главы
	case 18: Duration = 0.12f; break; // шаг по плитке (кухня, ванная)
	case 19: Duration = 0.15f; break; // шаг по бетону (лестница)
	default: break;
	}

	const int32 NumSamples = FMath::Max(1, FMath::RoundToInt(SampleRate * Duration));
	TArray<int16> PCM;
	PCM.SetNumUninitialized(NumSamples);

	FRandomStream Rnd(Kind * 7919 + 13);

	for (int32 i = 0; i < NumSamples; ++i)
	{
		const float T = static_cast<float>(i) / SampleRate;
		const float U = static_cast<float>(i) / NumSamples;   // 0..1 по времени
		float Sample = 0.f;

		switch (Kind)
		{
		case 0: // стук: короткий низкий удар с быстрым затуханием
			{
				const float Env = FMath::Exp(-T * 26.f);
				const float Tone = FMath::Sin(2.f * PI * 92.f * T);
				const float Body = FMath::Sin(2.f * PI * 168.f * T) * 0.45f;
				Sample = (Tone + Body) * Env;
			}
			break;

		case 1: // скрип двери: узкий резонанс с дрожанием частоты
			{
				const float Env = FMath::Sin(PI * U);          // плавный вход/выход
				const float Wobble = FMath::Sin(2.f * PI * 5.5f * T) * 26.f;
				const float Freq = 620.f + Wobble;
				Sample = FMath::Sin(2.f * PI * Freq * T) * 0.5f * Env;
				Sample += FMath::Sin(2.f * PI * Freq * 2.02f * T) * 0.18f * Env;
			}
			break;

		case 2: // шаг по дереву: шумовой всплеск, обрезанный по низам
			{
				const float Env = FMath::Exp(-T * 55.f);
				const float Noise = Rnd.FRandRange(-1.f, 1.f);
				const float Thump = FMath::Sin(2.f * PI * 74.f * T);
				Sample = (Noise * 0.55f + Thump * 0.65f) * Env;
			}
			break;

		case 18: // шаг по плитке: звонко и коротко (кухня, ванная)
			// В веб-прототипе шаг различался по покрытию: дерево 900 Гц,
			// плитка 2600, бетон 1900. В порте остался один «ступень» на
			// все полы — и кухня звучала как паркет: тело перестаёт
			// верить, что идёт по кафелю. Плитка — это короткий щелчок
			// с высоким резонансом и почти без низа.
			{
				const float Env = FMath::Exp(-T * 95.f);
				const float Noise = Rnd.FRandRange(-1.f, 1.f);
				const float Click = FMath::Sin(2.f * PI * 2400.f * T);
				const float Tap = FMath::Sin(2.f * PI * 640.f * T) * 0.35f;
				Sample = (Noise * 0.50f + Click * 0.42f + Tap * 0.30f) * Env;
			}
			break;

		case 19: // шаг по бетону: гулкий, с призвуком лестничной клетки
			{
				const float Env = FMath::Exp(-T * 38.f);
				const float Noise = Rnd.FRandRange(-1.f, 1.f);
				const float Thump = FMath::Sin(2.f * PI * 58.f * T);
				const float Ring = FMath::Sin(2.f * PI * 410.f * T) * 0.22f;
				Sample = (Noise * 0.45f + Thump * 0.72f + Ring) * Env;
			}
			break;

		case 3: // стингер: нарастающий диссонанс, две расстроенные волны
			{
				const float Env = FMath::SmoothStep(0.f, 0.35f, U) * (1.f - FMath::SmoothStep(0.55f, 1.f, U));
				const float F1 = 196.f * (1.f + U * 1.6f);
				const float F2 = 207.f * (1.f + U * 1.6f);   // расстройка = тревога
				Sample = (FMath::Sin(2.f * PI * F1 * T) + FMath::Sin(2.f * PI * F2 * T)) * 0.42f * Env;
				Sample += Rnd.FRandRange(-1.f, 1.f) * 0.10f * Env;
			}
			break;

		case 4: // тиканье: щелчок высокого фильтра
			{
				const float Env = FMath::Exp(-T * 130.f);
				Sample = (FMath::Sin(2.f * PI * 2100.f * T) * 0.6f
						+ Rnd.FRandRange(-1.f, 1.f) * 0.4f) * Env;
			}
			break;

		case 5: // шёпот: полосовой шум с медленной пульсацией, почти без тона
			{
				const float Env = FMath::Sin(PI * U);
				const float Pulse = 0.55f + 0.45f * FMath::Sin(2.f * PI * 6.3f * T);
				const float Tone = FMath::Sin(2.f * PI * 310.f * T) * 0.25f;
				Sample = (Rnd.FRandRange(-1.f, 1.f) * 0.75f + Tone) * Pulse * Env;
			}
			break;

		case 6: // детский гул: тихая минорная мелодия «себе под нос»
			{
				const int32 Step = FMath::Clamp((int32)(T / 0.45f), 0, 2);
				const float Base = (Step == 0) ? 220.f : ((Step == 1) ? 261.6f : 246.9f);
				const float Vib = 1.f + 0.012f * FMath::Sin(2.f * PI * 5.1f * T);
				const float Env = FMath::Sin(PI * U);
				Sample = (FMath::Sin(2.f * PI * Base * Vib * T) * 0.7f
						+ FMath::Sin(2.f * PI * Base * 2.f * Vib * T) * 0.2f) * Env;
			}
			break;

		case 7: // дыхание: шум, нарастающий и опадающий, как вдох-выдох
			{
				const float Env = FMath::Sin(PI * U);
				Sample = Rnd.FRandRange(-1.f, 1.f) * Env * 0.5f
					+ FMath::Sin(2.f * PI * 120.f * T) * Env * 0.12f;
			}
			break;

		case 8: // ЛУП сердцебиения: два удара («тук-тук») и тишина до конца такта
			{
				// 0.00 с — систола, 0.22 с — второй тон, дальше пауза
				auto Thump = [](float LocalT, float Freq, float Decay)
				{
					if (LocalT < 0.f) return 0.f;
					return FMath::Sin(2.f * PI * Freq * LocalT) * FMath::Exp(-LocalT * Decay);
				};
				Sample = Thump(T, 52.f, 11.f) * 1.0f
					+ Thump(T - 0.22f, 44.f, 13.f) * 0.72f;
				Sample *= 0.85f;
			}
			break;

		case 9: // ЛУП дыхания: вдох 0–2 с, выдох 2–4 с, стык бесшовный
			{
				const float In = FMath::Sin(PI * FMath::Clamp(T / 2.f, 0.f, 1.f));
				const float Out = FMath::Sin(PI * FMath::Clamp((T - 2.f) / 2.f, 0.f, 1.f));
				const float Env = FMath::Max(In, Out);
				// на вдохе шум «выше», на выдохе «ниже» — так слышно направление
				const float Tone = FMath::Sin(2.f * PI * (In > Out ? 190.f : 135.f) * T);
				Sample = (Rnd.FRandRange(-1.f, 1.f) * 0.7f + Tone * 0.12f) * Env * 0.6f;
			}
			break;

		case 10: // ФОН: гул дома — низкая сеть + еле слышный шум воздуха.
			// Бесшовность обязательна: луп играет постоянно, и любой
			// щелчок на стыке слышен как треск каждые 6 секунд.
			// Поэтому все частоты кратны длительности: за 6 с фаза
			// каждой синусоиды замыкается ровно в ноль.
			{
				// 50 Гц — фон электросети (кратно 1/6 с: 300 периодов)
				const float Mains = FMath::Sin(2.f * PI * 50.f * T) * 0.10f;
				// 100 Гц — «трансформатор» подъезда
				const float Hum = FMath::Sin(2.f * PI * 100.f * T) * 0.045f;
				// 16.67 Гц — 100 периодов за 6 с: очень низкое «дыхание» дома
				const float Room = FMath::Sin(2.f * PI * (100.f / 6.f) * T) * 0.12f;
				// Шум воздуха. Rnd недетерминирован, поэтому на стыке фазы
				// не сходятся — гасим его в первых и последних 80 мс.
				const float EdgeT = FMath::Min(T, Duration - T);
				const float Gate = FMath::Clamp(EdgeT / 0.08f, 0.f, 1.f);
				const float Air = Rnd.FRandRange(-1.f, 1.f) * 0.055f * Gate;

				Sample = (Mains + Hum + Room) * 0.55f + Air;
			}
			break;

		case 11: // ЩЕЛЧОК ВЫКЛЮЧАТЕЛЯ.
			// Выключатель в спальне — поворотный момент сюжета, и он
			// происходил в полной тишине: свет гас, а слух не получал
			// ничего. Мозг ждёт щелчка, его отсутствие читается как баг.
			// Механика: очень короткий шумовой всплеск + щелчок корпуса.
			{
				const float Env = FMath::Exp(-T * 90.f);        // 11 мс
				const float Click = Rnd.FRandRange(-1.f, 1.f);
				const float Body = FMath::Sin(2.f * PI * 1400.f * T) * 0.5f;
				Sample = (Click * 0.7f + Body) * Env;
			}
			break;

		case 17: // ВЫДОХ ПОД ТИТРОМ ГЛАВЫ.
			// Титр главы — самый «дорогой» визуальный момент в игре:
			// медленное проявление, тонкая линия, подъём на пару пикселей.
			// И он появлялся в полной тишине, то есть читался как
			// надпись поверх кадра, а не как заставка. Короткий низкий
			// выдох (как будто дом переводит дух между главами) ставит
			// точку в конце сцены и отделяет её от следующей.
			{
				const float Env = FMath::Sin(PI * FMath::Clamp(U, 0.f, 1.f));
				const float Fall = FMath::Pow(FMath::Clamp(U * 1.1f, 0.f, 1.f), 1.4f);
				const float F1 = FMath::Lerp(96.f, 58.f, Fall);
				const float F2 = FMath::Lerp(144.f, 87.f, Fall);
				const float Air = Rnd.FRandRange(-1.f, 1.f) * 0.10f * (1.f - Fall);
				Sample = (FMath::Sin(2.f * PI * F1 * T) * 0.40f
					+ FMath::Sin(2.f * PI * F2 * T) * 0.14f
					+ Air) * Env;
			}
			break;

		case 16: // ФИНАЛЬНЫЙ ТОН.
			// Карточка концовки появлялась в абсолютной тишине — после
			// стингера, гула и удара тела пауза в четыре секунды звучит
			// как обрыв звука, а не как точка. Низкий тон, уходящий
			// вниз на полтона за всё время: он не мелодия, он — выдох,
			// с которым карточка ложится на экран.
			{
				const float Env = FMath::Sin(PI * U);                 // вход-выход
				const float Fall = FMath::Pow(FMath::Clamp(U * 1.08f, 0.f, 1.f), 1.35f);
				// 55 -> 41 Гц: почти до порога слышимости
				const float F1 = FMath::Lerp(55.f, 41.f, Fall);
				const float F2 = FMath::Lerp(82.5f, 61.5f, Fall);     // квинта
				// очень медленное биение — «дыхание» тона
				const float Beat = 0.78f + 0.22f * FMath::Sin(2.f * PI * 0.42f * T);
				Sample = (FMath::Sin(2.f * PI * F1 * T) * 0.55f
					+ FMath::Sin(2.f * PI * F2 * T) * 0.16f
					+ FMath::Sin(2.f * PI * F1 * 2.f * T) * 0.07f) * Env * Beat;
			}
			break;

		case 15: // ТЕЛО ОСЕДАЕТ НА ПОЛ.
			// Герой падает навзничь в финале — и это происходило без
			// единого звука. Падение человека весит: низкий удар,
			// короткий шорох одежды, и всё это не громче дыхания.
			{
				const float Impact = FMath::Exp(-T * 16.f);
				const float Thud = FMath::Sin(2.f * PI * 62.f * T) * 0.8f
					+ FMath::Sin(2.f * PI * 118.f * T) * 0.35f;
				const float Cloth = Rnd.FRandRange(-1.f, 1.f) * 0.25f
					* FMath::Exp(-T * 7.f) * FMath::Sin(PI * FMath::Min(1.f, T * 2.5f));
				Sample = Thud * Impact + Cloth;
			}
			break;

		case 14: // ЖУРНАЛ: короткий тихий шорох.
			// Панель записей раскрывалась в полной тишине — при том что
			// всё остальное в игре звучит. Тон не «клик интерфейса»,
			// а шорох листа: журнал рукописный, и звук должен быть
			// из того же мира, а не из меню.
			{
				const float Env = FMath::Exp(-U * 5.5f) * FMath::Sin(PI * FMath::Min(1.f, U * 4.f));
				const float Noise = Rnd.FRandRange(-1.f, 1.f);
				const float Hi = FMath::Sin(2.f * PI * 2600.f * T) * 0.10f;
				Sample = (Noise * 0.45f + Hi) * Env * 0.7f;
			}
			break;

		case 13: // ШЕЛЕСТ БУМАГИ.
			// Записка на зеркале читалась в полной тишине: игрок нажимал
			// E, в углу появлялся текст, и ни одного звука — как будто
			// бумага появилась сама, а не он её развернул.
			// Механика: короткие шумовые всплески с быстрым дрожанием
			// огибающей — так звучит лист, который берут в руки.
			{
				const float Env = FMath::Sin(PI * U);                     // вход и выход
				const float Rustle = FMath::Sin(2.f * PI * 11.f * T) * 0.5f + 0.5f;
				const float Burst = FMath::Sin(2.f * PI * 23.f * T + 1.1f) * 0.35f + 0.65f;
				const float Noise = Rnd.FRandRange(-1.f, 1.f);
				// высокочастотная составляющая: шелест живёт выше 2 кГц
				const float Hi = FMath::Sin(2.f * PI * 3100.f * T) * 0.12f;
				Sample = (Noise * 0.55f + Hi) * Env * Rustle * Burst * 0.8f;
			}
			break;

		case 12: // «ВЗДОХ ДОМА»: лампы умирают не мгновенно.
			// Два тона, уходящих вниз по частоте (160 -> 40 Гц), и шум,
			// который уходит вместе с ними. Читается как выдох — то есть
			// как будто дом выключил свет сам, а не выключатель.
			{
				const float Env = FMath::Sin(PI * U);                      // вход-выход
				const float Fall = FMath::Pow(FMath::Clamp(U * 1.15f, 0.f, 1.f), 1.6f);
				const float F1 = FMath::Lerp(160.f, 38.f, Fall);
				const float F2 = FMath::Lerp(240.f, 61.f, Fall);           // квинта
				const float Low = FMath::Sin(2.f * PI * F1 * T) * 0.42f;
				const float Low2 = FMath::Sin(2.f * PI * F2 * T) * 0.18f;
				const float Air = Rnd.FRandRange(-1.f, 1.f) * 0.14f * (1.f - Fall);
				Sample = (Low + Low2 + Air) * Env;
			}
			break;
		}

		PCM[i] = static_cast<int16>(FMath::Clamp(Sample, -1.f, 1.f) * 32760.f);
	}

	// USoundWave держит сырой PCM и играется без импорта ассета.
	USoundWave* Wave = NewObject<USoundWave>(this);
	if (!Wave) return nullptr;

	Wave->SetSampleRate(SampleRate);
	Wave->NumChannels = 1;
	Wave->Duration = Duration;
	Wave->SoundGroup = SOUNDGROUP_Default;
	// Гул дома (10) тоже луп — и это было пропущено: он играл шесть
	// секунд после старта и замолкал навсегда. AmbientComp создаётся
	// один раз и не пересоздаётся, поэтому фоновая атмосфера просто
	// исчезала, и вся игра дальше шла в тишине, кроме событийных звуков.
	Wave->bLooping = (Kind == 8 || Kind == 9 || Kind == 10);   // лупы: сердце, дыхание, гул

	// DecompressionType публичное поле и по умолчанию DTYPE_Setup. В этом
	// состоянии движок ищет СЖАТЫЕ данные (их у нас нет) и звучит тишиной.
	// DTYPE_Preview = «PCM уже распакован и лежит в RawPCMData» — ровно наш случай.
	Wave->DecompressionType = DTYPE_Preview;

	// Копируем буфер в RawPCMData: движок сам создаст сэмпл при первом проигрывании.
	Wave->RawPCMDataSize = PCM.Num() * sizeof(int16);
	Wave->RawPCMData = static_cast<uint8*>(FMemory::Malloc(Wave->RawPCMDataSize));
	FMemory::Memcpy(Wave->RawPCMData, PCM.GetData(), Wave->RawPCMDataSize);

	ProceduralCache.Add(Kind, Wave);
	return Wave;
}

USoundBase* UKvHorrorSubsystem::GetKnockSound()
{
	return KnockCue ? KnockCue : MakeProceduralSound(0);
}

USoundBase* UKvHorrorSubsystem::GetFootstepSound()
{
	if (FootstepParquet) return FootstepParquet;
	if (FootstepStone)   return FootstepStone;
	return MakeProceduralSound(2);
}

USoundBase* UKvHorrorSubsystem::GetStingerSound()
{
	return StingerCue ? StingerCue : MakeProceduralSound(3);
}

USoundBase* UKvHorrorSubsystem::GetClockSound()
{
	return ClockCue ? ClockCue : MakeProceduralSound(4);
}

USoundBase* UKvHorrorSubsystem::GetCreakSound()
{
	return DoorCreakCue ? DoorCreakCue : MakeProceduralSound(1);
}

void UKvHorrorSubsystem::Initialize(FSubsystemCollectionBase& Collection)
{
	Super::Initialize(Collection);

	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().SetTimer(MixTimer, [this]() { UpdateMix(); }, 0.15f, true);
	}
}

void UKvHorrorSubsystem::Deinitialize()
{
	// Гасим все лупы вручную. Компоненты живут на UWorld, а не на этой
	// подсистеме: при смене мира или её пересоздании они переживают
	// владельца и продолжают играть «сами по себе» — сердце стучит,
	// фон гудит уже в новом мире.
	if (AmbientComp) { AmbientComp->Stop(); AmbientComp = nullptr; }
	if (HeartComp)   { HeartComp->Stop();   HeartComp = nullptr; }
	if (BreathComp)  { BreathComp->Stop();  BreathComp = nullptr; }

	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(MixTimer);
		// Отложенный «вздох дома» тоже снимаем: иначе он доиграет
		// уже в другом мире, поверх чужой тишины.
		W->GetTimerManager().ClearTimer(LightsSighTimer);
	}
	Super::Deinitialize();
}

void UKvHorrorSubsystem::RegisterFootstep(float Strength)
{
	FootstepBudget -= Strength;
	if (FootstepBudget > 0.f) return;
	// БЮДЖЕТ ШАГА — ИЗ ФИЗИКИ, А НЕ НА ГЛАЗ.
	// При ходьбе 160 см/с шаг должен звучать примерно раз в 0.45 с
	// (72 см на шаг, 2.2 шага в секунду). Стояло 0.62 — это 100 см на
	// шаг при скорости обычного бега: ноги визуально «плыли», а звук
	// отставал от корпуса. На спринте 300 см/с бюджет 0.30 давал
	// 105 см на шаг, что для бега тоже редко (норма 110-130).
	//
	// Fear сокращает шаг ещё сильнее: в панике человек семенит.
	FootstepBudget = GetStepBudget(Fear);

	if (!GetWorld()) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC) return;

	APawn* Pawn = PC->GetPawn();
	const FVector FootLoc = Pawn ? Pawn->GetActorLocation() : FVector::ZeroVector;

	// ШАГ ЗВУЧИТ ПО ПОКРЫТИЮ, А НЕ ОДНИМ «СТУПНЕМ» НА ВСЁ.
	// В веб-прототипе шаг различался: дерево / плитка / бетон. В порте
	// остался один звук — и кухня с ванной звучали как паркет, а лестница
	// как комната. Тело перестаёт верить, что идёт по кафелю.
	// Комнату берём у сюжетной подсистемы: она уже знает планировку.
	FName Room = NAME_None;
	if (UKvStorySubsystem* Story = GetWorld()->GetSubsystem<UKvStorySubsystem>())
	{
		Room = Story->GetRoomAt(FootLoc);
	}

	const bool bParquet = (Room == TEXT("living") || Room == TEXT("hall") || Room == TEXT("bedroom"));
	const bool bTile    = (Room == TEXT("kitchen") || Room == TEXT("bath") || Room == TEXT("storage"));
	const bool bConcrete = (Room == TEXT("stair"));

	USoundBase* Cue = nullptr;
	if (bTile)
	{
		Cue = FootstepStone ? FootstepStone : MakeProceduralSound(18);
	}
	else if (bConcrete)
	{
		Cue = MakeProceduralSound(19);
	}
	else if (bParquet)
	{
		Cue = FootstepParquet ? FootstepParquet : MakeProceduralSound(2);
	}
	else
	{
		// вне квартиры/не опознали комнату — общий шаг
		Cue = (FootstepParquet || FootstepStone) ? GetFootstepSound() : MakeProceduralSound(2);
	}
	if (!Cue) return;

	// шаги — не громкие: они должны пугать тишиной, а не громкостью
	PlaySfxAt(Cue, FootLoc, 0.12f + Fear * 0.10f, FMath::FRandRange(0.94f, 1.06f));
}

void UKvHorrorSubsystem::ModifyHeartRate(float Delta)
{
	HeartRate = FMath::Clamp(HeartRate + Delta, 0.18f, 1.25f);

	// Отмечаем, что пульс «живой»: разгон от бега и от дрожи присутствия
	// должен иметь обратный ход, иначе сердце один раз разогналось за
	// всю игру и стучит учащённо в тихой спальне.
	HeartRateHold = 1.2f;
}

void UKvHorrorSubsystem::SetFear(float NewFear)
{
	Fear = FMath::Clamp(NewFear, 0.f, 1.f);
}

void UKvHorrorSubsystem::PlayKnock(const FVector& At, int32 Count, float Force)
{
	if (!GetWorld()) return;
	// проверяем, что звук вообще есть — иначе нечего и планировать
	if (!GetKnockSound()) return;

	// три удара с паузами — ритм из веб-среза
	const float Gap = 0.34f;
	for (int32 i = 0; i < Count; ++i)
	{
		FTimerHandle H;
		const float Delay = i * Gap;
		const float Volume = FMath::Clamp(0.55f + i * 0.1f, 0.f, 1.f) * Force;
		// Cue берём ЗАНОВО внутри лямбды, а не захватываем сырой указатель:
		// PROCEDURAL-волна живёт в ProceduralCache и может быть собрана GC,
		// если между постановкой таймера и выстрелом случится сборка мусора.
		GetWorld()->GetTimerManager().SetTimer(H, [this, At, Volume]()
		{
			if (!GetWorld()) return;
			if (USoundBase* C = GetKnockSound())
			{
				PlaySfxAt(C, At, Volume, FMath::FRandRange(0.97f, 1.03f));
			}
			SetFear(FMath::Min(1.f, Fear + 0.12f));
		}, Delay, false);
	}
}

void UKvHorrorSubsystem::PlayDoorSwing(const FVector& At, bool bSlam)
{
	USoundBase* Cue = DoorSwingCue ? DoorSwingCue : GetCreakSound();
	if (!Cue || !GetWorld()) return;
	PlaySfxAt(Cue, At, bSlam ? 0.8f : 0.45f, FMath::FRandRange(0.92f, 1.05f));
}

void UKvHorrorSubsystem::PlayDoorRattle(const FVector& At)
{
	USoundBase* Cue = DoorRattleCue ? DoorRattleCue : GetKnockSound();
	if (!Cue || !GetWorld()) return;
	PlaySfxAt(Cue, At, 0.55f, FMath::FRandRange(0.95f, 1.05f));
	SetFear(FMath::Min(1.f, Fear + 0.06f));
}

void UKvHorrorSubsystem::PlayDoorCreakTick(const FVector& At, float DeltaSeconds)
{
	CreakBudget += DeltaSeconds;
	if (CreakBudget < 0.28f) return;
	CreakBudget = 0.f;

	USoundBase* Cue = GetCreakSound();
	if (!Cue || !GetWorld()) return;
	PlaySfxAt(Cue, At, 0.18f, FMath::FRandRange(0.9f, 1.1f));
}

void UKvHorrorSubsystem::PlayStinger()
{
	USoundBase* Stinger = GetStingerSound();
	if (!Stinger || !GetWorld()) return;
	PlaySfx2D(Stinger, 0.9f, FMath::FRandRange(0.96f, 1.04f));
	SetFear(1.f);

	// ТРЯСКА. Раньше здесь стояло «if (FearShake) PC->ClientStartCameraShake(...)»,
	// а FearShake — это TSubclassOf<UCameraShakeBase> без единого ассета в
	// проекте. Условие всегда ложное, значит камера не дрогнула ни разу за
	// всю игру: стингер орал, страх прыгал на 1.0, а картинка стояла.
	//
	// Теперь тряску делает сам персонаж — у него уже есть камера и один
	// общий расчёт трансформа за кадр (дыхание+шаг+тряска).
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (AKvCharacter* Chr = Cast<AKvCharacter>(PC->GetPawn()))
		{
			Chr->AddCameraShake(3.2f, 0.55f);
		}
		// Ассет, если его когда-нибудь подключат, тоже отработает.
		if (FearShake) PC->ClientStartCameraShake(FearShake);
	}
}

void UKvHorrorSubsystem::PlayWhisper(float Intensity)
{
	if (!GetWorld()) return;
	USoundBase* Cue = WhisperCue ? WhisperCue : MakeProceduralSound(5);
	if (!Cue) return;

	// Шёпот звучит ИЗ ТОЧКИ, а не в голове. Единственный вызов — из
	// AKvCreature::AppearAt, то есть шепчет фигура, которая стоит в
	// конкретном месте: в конце коридора или за дверью. Как 2D этот
	// звук приклеивался к наушникам, и фигура «шептала в ухо», даже
	// когда стояла в другом конце квартиры — что выдавало её положение
	// с точностью до наоборот.
	const FVector At = WhisperFrom.IsNearlyZero()
		? (GetWorld()->GetFirstPlayerController() && GetWorld()->GetFirstPlayerController()->GetPawn()
			? GetWorld()->GetFirstPlayerController()->GetPawn()->GetActorLocation()
			: FVector::ZeroVector)
		: WhisperFrom;

	PlaySfxAt(Cue, At, 0.42f * Intensity, FMath::FRandRange(0.9f, 1.1f));
}

void UKvHorrorSubsystem::PlayClockTick()
{
	USoundBase* Tick = GetClockSound();
	if (!Tick || !GetWorld()) return;
	PlaySfx2D(Tick, 0.30f, FMath::FRandRange(0.99f, 1.01f));
}

void UKvHorrorSubsystem::PlayBreath()
{
	if (!GetWorld()) return;
	USoundBase* Cue = BreathCue ? BreathCue : MakeProceduralSound(7);
	if (!Cue) return;
	PlaySfx2D(Cue, 0.25f, FMath::FRandRange(0.95f, 1.05f));
}

void UKvHorrorSubsystem::PlayChildHum()
{
	// ключевой стингер сюжета: страх растёт даже если ассет не подставлен
	SetFear(FMath::Min(1.f, Fear + 0.25f));
	if (!GetWorld()) return;
	USoundBase* Cue = ChildHumCue ? ChildHumCue : MakeProceduralSound(6);
	if (!Cue) return;
	PlaySfx2D(Cue, 0.30f, 0.98f);
}

void UKvHorrorSubsystem::PlayPeepholeOn()
{
	if (!GetWorld()) return;
	USoundBase* Cue = PeepholeCue ? PeepholeCue : GetCreakSound();
	if (!Cue) return;
	PlaySfx2D(Cue, 0.5f);
}

void UKvHorrorSubsystem::UnfreezeBreathing()
{
	// Идемпотентность. Раньше функция создавала компонент каждый раз,
	// не глядя на существующий, а bBreathFrozen только записывался и
	// никем не читался. Один лишний вызов — и на свете два зацикленных
	// звука дыхания с вдвое громким «хрипом» в наушниках.
	if (BreathComp) return;

	if (!GetWorld()) return;
	USoundBase* Loop = BreathLoop ? BreathLoop : MakeProceduralSound(9);
	if (!Loop) return;
	APlayerController* PC = GetWorld()->GetFirstPlayerController();
	if (!PC || !PC->GetPawn()) return;
	BreathComp = UGameplayStatics::CreateSound2D(GetWorld(), Loop, 0.18f, 1.f, 0.f, nullptr, false, false);
	if (BreathComp) BreathComp->Play();
}

void UKvHorrorSubsystem::ResetHorror()
{
	Fear = 0.f;
	HeartRate = 0.22f;
	HeartRateHold = 0.f;
	// Огибающую обязательно в ноль: иначе новая игра начнётся с того,
	// что сердце ещё дозвучивает от прошлого испуга.
	HeartFade = 0.f;
	FootstepBudget = 0.f;
	CreakBudget = 0.f;

	if (HeartComp)
	{
		HeartComp->Stop();
		HeartComp = nullptr;
	}
	if (BreathComp)
	{
		BreathComp->Stop();
		BreathComp = nullptr;
	}
	// Фон не гасим в ResetHorror: он должен звучать и в новой игре.
	// Только возвращаем базовую громкость — страх уже сброшен выше,
	// UpdateMix сам опустит её до 0.28 в следующем тике.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(MixTimer);
		W->GetTimerManager().SetTimer(MixTimer, [this]() { UpdateMix(); }, 0.15f, true);
	}
}

void UKvHorrorSubsystem::PlayLightsOut(const FVector& At)
{
	if (!GetWorld()) return;

	// Щелчок — от выключателя, то есть 3D в точке. Вздох — 2D: он не
	// «из точки», он сразу везде, потому что гаснет весь дом.
	if (USoundBase* Click = MakeProceduralSound(11))
	{
		PlaySfxAt(Click, At, 0.75f, 1.f);
	}
	// Вздох чуть позже щелчка: сначала контакт, потом темнота.
	// Таймер — ПОЛЕМ, не локальной переменной. Локальный FTimerHandle
	// нечем отменить, и после рестарта эта лямбда прилетела бы в новую
	// сессию, сыграв «вздох» посреди тихой спальни.
	if (UWorld* W = GetWorld())
	{
		W->GetTimerManager().ClearTimer(LightsSighTimer);
		W->GetTimerManager().SetTimer(LightsSighTimer, [this]()
		{
			if (!GetWorld()) return;
			if (USoundBase* S = MakeProceduralSound(12))
			{
				PlaySfx2D(S, 0.55f);
			}
		}, 0.06f, false);
	}
}

void UKvHorrorSubsystem::PlaySwitchClick(const FVector& At)
{
	if (!GetWorld()) return;
	if (USoundBase* Click = MakeProceduralSound(11))
	{
		PlaySfxAt(Click, At, 0.75f, 1.f);
	}
}

void UKvHorrorSubsystem::PlayPaperRustle(const FVector& At)
{
	if (!GetWorld()) return;
	if (USoundBase* Rustle = MakeProceduralSound(13))
	{
		PlaySfxAt(Rustle, At, 0.5f, FMath::FRandRange(0.96f, 1.05f));
	}
}

void UKvHorrorSubsystem::PlayJournalOpen()
{
	if (!GetWorld()) return;
	if (USoundBase* S = MakeProceduralSound(14))
	{
		PlaySfx2D(S, 0.35f);
	}
}

void UKvHorrorSubsystem::PlayBodyFall(const FVector& At)
{
	if (!GetWorld()) return;
	if (USoundBase* Fall = MakeProceduralSound(15))
	{
		PlaySfxAt(Fall, At, 0.55f, 1.f);
	}
}

void UKvHorrorSubsystem::PlayEndingTone()
{
	if (!GetWorld()) return;
	if (USoundBase* Tone = MakeProceduralSound(16))
	{
		PlaySfx2D(Tone, 0.42f);
	}
}

void UKvHorrorSubsystem::PlayChapterBreathe()
{
	if (USoundBase* Sigh = MakeProceduralSound(17))
	{
		PlaySfx2D(Sigh, 0.30f);
	}
}

void UKvHorrorSubsystem::PlaySfx2D(USoundBase* Sound, float Volume, float Pitch)
{
	if (bMuted || !Sound || !GetWorld()) return;
	UGameplayStatics::PlaySound2D(GetWorld(), Sound, Volume, Pitch);
}

void UKvHorrorSubsystem::PlaySfxAt(USoundBase* Sound, const FVector& At, float Volume, float Pitch)
{
	if (bMuted || !Sound || !GetWorld()) return;

	// ЗАТУХАНИЕ ПО РАССТОЯНИЮ.
	// Все звуки мира — стук в дверь, шаги, скрип, выключатель — играли
	// через PlaySoundAtLocation БЕЗ USoundAttenuation: класс был объявлен
	// в заголовке и ни разу не использован. То есть стук в дверь
	// подъезда с другого конца квартиры звучал вплотную к уху, а скрип
	// двери спальни не слабел при отходе в кухню. Пространство
	// переставало быть пространством — единственный канал, который
	// сообщает мозгу «это там, не здесь», был выключен.
	//
	// Считаем множитель сами: обратный квадрат в пределах 12 м, с полом
	// 0.15, чтобы дальний звук не исчезал в ноль совсем (дверь в конце
	// коридора всё-таки слышна). Так поведение совпадает на всех
	// платформах и не зависит от ассета аттенюации, которого нет.
	float DistGain = 1.f;
	if (APlayerController* PC = GetWorld()->GetFirstPlayerController())
	{
		if (APawn* P = PC->GetPawn())
		{
			const float D = FVector::Dist(P->GetActorLocation(), At);
			// 100 см — «вплотную», за 1200 см — тишина
			DistGain = FMath::Clamp(1.f / (1.f + FMath::Square(D / 380.f)), 0.15f, 1.f);
		}
	}

	UGameplayStatics::PlaySoundAtLocation(GetWorld(), Sound, At, Volume * DistGain, Pitch);
}

void UKvHorrorSubsystem::UpdateMix()
{
	if (bMuted) return;

	// ПУЛЬС ДОЛЖЕН УСПОКАИВАТЬСЯ.
	// HeartRate поднимался бегом и дрожью присутствия, но не опускался
	// никогда: единственный сброс — ResetHorror при новой игре. То есть
	// один раз побегав, игрок до конца прохождения ходил с учащённым
	// сердцем, а на финале это уже не производило впечатления, потому
	// что было нормой.
	//
	// Спад с задержкой 1.2 с: короткий отдых не должен мгновенно
	// успокаивать, иначе перебежка между комнатами «обнуляла» испуг.
	const float TickStep = 0.15f;                 // период этого таймера
	if (HeartRateHold > 0.f)
	{
		HeartRateHold -= TickStep;
	}
	else
	{
		HeartRate = FMath::Max(0.22f, HeartRate - TickStep * 0.16f);
	}

	// Фон запускаем ЛЕНИВО, из первого же тика микшера. В Initialize()
	// это делать нельзя: подсистема создаётся раньше, чем мир готов
	// играть звук, и CreateSound2D там вернёт nullptr.
	if (!AmbientComp && GetWorld())
	{
		if (USoundBase* Loop = MakeProceduralSound(10))
		{
			AmbientComp = UGameplayStatics::CreateSound2D(GetWorld(), Loop, 0.f, 1.f, 0.f, nullptr, false, false);
			if (AmbientComp)
			{
				AmbientComp->Play();
			}
		}
	}
	if (AmbientComp)
	{
		// Гул подрастает со страхом: в спокойной спальне он почти не
		// слышен, а к финалу дом «гудит» в полную силу. Это дешёвый
		// способ держать напряжение без единой ноты музыки.
		AmbientComp->SetVolumeMultiplier(FMath::Lerp(0.28f, 0.62f, Fear));
	}

	// сердцебиение стартует само, как только страх поднимается выше порога;
	// ассета может не быть — тогда играем синтезированный луп
	// Порог 0.22, а не 0.08: стартовый страх новой игры — 0.12, и при таком
	// пороге сердце начинало стучать ровно в тот момент, когда игрок только
	// что проснулся в тихой спальне. Стучать оно должно, когда страшно.
	if (!HeartComp && Fear > 0.22f && GetWorld())
	{
		USoundBase* Loop = HeartbeatLoop ? HeartbeatLoop : MakeProceduralSound(8);
		if (Loop)
		{
			HeartComp = UGameplayStatics::CreateSound2D(GetWorld(), Loop, 0.f, 1.f, 0.f, nullptr, false, false);
			if (HeartComp) HeartComp->Play();
		}
	}
	if (HeartComp)
	{
		// Сердце не просто включается на пороге — оно должно и УХОДИТЬ.
		// Раньше после первого испуга луп стучал до конца сессии: страх
		// падал до 0.1, а громкость оставалась слышимой, потому что
		// множитель считался от прежнего значения и никогда не обнулялся.
		// Теперь ниже порога громкость плавно сходит на нет и компонент
		// останавливается, чтобы освободить голос микшера.
		if (Fear <= 0.22f)
		{
			HeartFade -= 0.15f / 1.2f;             // 1.2 с на затухание
			if (HeartFade <= 0.f)
			{
				HeartFade = 0.f;
				HeartComp->Stop();
				HeartComp = nullptr;
				// НЕ return. Здесь стоял выход из функции, и он перескакивал
				// через обновление громкости дыхания ниже: стоило сердцу
				// затихнуть, как дыхание замирало на значении, которое
				// было в тот момент, и больше не реагировало на страх
				// до следующего испуга. Ровно та же ошибка, что уже была
				// с HeartRate — «звук есть, но не живёт».
				// Дальше по функции идёт только обновление BreathComp,
				// HeartComp уже nullptr и обёрнут в if.
			}
		}
		else
		{
			HeartFade = FMath::Min(1.f, HeartFade + 0.15f / 0.5f);   // 0.5 с на вход
		}

		const float Gain = FMath::Clamp(Fear * 0.55f, 0.f, 0.7f) * HeartFade;
		HeartComp->SetVolumeMultiplier(Gain);
		// ПУЛЬС ДОЛЖЕН ЗАВИСЕТЬ ОТ УЖАСА, А НЕ ТОЛЬКО ОТ БЕГА.
		// HeartRate поднимает лишь ModifyHeartRate, а он вызывается
		// единственный раз — из бега в KvCharacter. То есть на 100%
		// страха, когда за дверью стоит фигура, сердце стучало с той же
		// частотой, что и на пороге 22%. Внешне это «сердце есть»,
		// по ощущениям — не бьётся.
		//
		// Берём максимум из бега и страха: бег по-прежнему разгоняет,
		// но и чистый страх разгоняет тоже.
		const float Drive = FMath::Clamp(FMath::Max(HeartRate, Fear * 1.15f), 0.f, 1.0f);
		const float Pitch = FMath::Lerp(0.92f, 1.30f, Drive);
		HeartComp->SetPitchMultiplier(Pitch);
	}
	if (BreathComp)
	{
		BreathComp->SetVolumeMultiplier(FMath::Clamp(0.10f + Fear * 0.35f, 0.05f, 0.5f));
	}
}

void UKvHorrorSubsystem::ToggleMute()
{
	bMuted = !bMuted;
	if (bMuted)
	{
		// ГУЛ ДОМА ТОЖЕ. Он постоянный компонент, а не разовый вызов,
		// и в списке его не было: UpdateMix при мьюте выходит первой
		// же строкой, поэтому громкость гула замирала на последнем
		// значении и он звучал дальше — тише сердца, но звучал.
		// То есть «выключить звук» выключало не всё равно.
		if (AmbientComp) AmbientComp->SetVolumeMultiplier(0.f);
		if (HeartComp) HeartComp->SetVolumeMultiplier(0.f);
		if (BreathComp) BreathComp->SetVolumeMultiplier(0.f);
	}
	// При снятии мьюта громкости вернёт ближайший тик UpdateMix:
	// он снова выставляет и гул, и сердце, и дыхание.
}
