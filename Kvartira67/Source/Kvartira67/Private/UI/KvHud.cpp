#include "UI/KvHud.h"
#include "Horror/KvPeepholeActor.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Core/KvCharacter.h"

#include "Engine/Canvas.h"
// FPlatformTime::Seconds() для реального времени на паузе. CoreMinimal.h
// его тянет не во всех версиях движка, поэтому включён явно.
#include "HAL/PlatformTime.h"
// FCanvasTextItem и EFontDrawStyle объявлены именно здесь; Engine/Canvas.h
// подтягивает их не во всех конфигурациях, и курсив без этого include
// не собрался бы.
#include "CanvasItem.h"
#include "Engine/Engine.h"
#include "Engine/Font.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"
#include "Kismet/GameplayStatics.h"
#include "EngineUtils.h"
#include "Kismet/KismetSystemLibrary.h"
#include "Core/KvPlayerController.h"

AKvHud::AKvHud()
{
	PrimaryActorTick.bCanEverTick = false;
	FontBig = GEngine ? GEngine->GetLargeFont() : nullptr;
	FontSmall = GEngine ? GEngine->GetMediumFont() : nullptr;
	if (!FontSmall && GEngine) FontSmall = GEngine->GetSmallFont();
	if (!FontSmall && GEngine) FontSmall = GEngine->GetTinyFont();
	if (!FontBig && GEngine) FontBig = GEngine->GetMediumFont();
	if (!FontBig) FontBig = FontSmall;
}

void AKvHud::ShowSubtitle(const FText& Text, float Duration, bool bItalic)
{
	SubtitleText = Text;
	SubtitleDuration = Duration;
	SubtitleTime = Duration;
	SubtitleItalic = bItalic;
}

void AKvHud::ShowToast(const FText& Text, float Duration)
{
	ToastText = Text;
	ToastDuration = Duration;
	ToastTime = Duration;
}

void AKvHud::ShowTaskDone(const FString& TaskText)
{
	TaskDoneText = TaskText;
	TaskDoneDuration = 2.6f;
	TaskDoneTime = TaskDoneDuration;
}

void AKvHud::SetPrompt(const FText& Text)
{
	PromptText = Text;
}

void AKvHud::SetChapterSubtitle(const FString& InChapterName)
{
	ChapterName = InChapterName;
}

void AKvHud::ShowChapterCard(const FText& Title, float Duration)
{
	ChapterTitle = Title;
	ChapterDuration = Duration;
	ChapterTime = Duration;
}

void AKvHud::ShowEndingCard(EKvEnding Ending)
{
	EndingKind = Ending;
	bEndingShown = true;
	// Всегда с чистого листа: без сброса вторая концовка в той же сессии
	// появилась бы сразу, без затемнения — оно уже «доиграно» до 1.0.
	EndingFade = 0.f;
}

void AKvHud::HideEndingCard()
{
	bEndingShown = false;
	EndingKind = EKvEnding::None;
	// Сбрасываем затемнение: иначе после «Пройти снова» экран остался бы
	// чёрным до первого кадра новой игры.
	EndingFade = 0.f;
}

void AKvHud::RestartStartFade()
{
	StartFade = 1.f;
	StartFadeClock = 0.f;
	bStartFadeActive = true;
}

void AKvHud::UpdateStartFade(float DeltaSeconds)
{
	if (!bStartFadeActive) return;

	StartFadeClock += DeltaSeconds;
	const float FadeTime = 2.2f;                       // длительность проявления
	const float Elapsed = StartFadeClock - StartFadeHold;

	if (Elapsed >= FadeTime)
	{
		StartFade = 0.f;
		bStartFadeActive = false;
	}
	else if (Elapsed > 0.f)
	{
		// SmoothStep, а не линейно: линейное затухание глаз читает как
		// «щёлкнул выключатель», кривую — как «привык к темноте».
		StartFade = 1.f - FMath::SmoothStep(0.f, 1.f, Elapsed / FadeTime);
	}
	else
	{
		StartFade = 1.f;
	}
}

void AKvHud::DrawStartFade()
{
	if (StartFade > 0.001f && Canvas)
	{
		DrawRect(FLinearColor(0.f, 0.f, 0.f, StartFade), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);
	}
}

void AKvHud::DrawHUD()
{
	Super::DrawHUD();

	if (!Canvas) return;

	// GEngine в конструкторе CDO может быть ещё null — тогда шрифты не разрешились,
	// и весь HUD молча не рисовался. Берём их здесь.
	if (!FontBig || !FontSmall)
	{
		if (GEngine)
		{
			if (!FontBig)   FontBig   = GEngine->GetLargeFont() ? GEngine->GetLargeFont() : GEngine->GetMediumFont();
			if (!FontSmall) FontSmall = GEngine->GetMediumFont() ? GEngine->GetMediumFont() : GEngine->GetSmallFont();
		}
		if (!FontSmall) FontSmall = GEngine ? GEngine->GetTinyFont() : nullptr;
		if (!FontBig) FontBig = FontSmall;
	}

	// финальная карточка — единственный экран, где слушаем клавиши
	if (bEndingShown)
	{
		if (APlayerController* PC = PlayerOwner)
		{
			if (PC->WasInputKeyJustPressed(EKeys::Enter) || PC->WasInputKeyJustPressed(EKeys::SpaceBar))
			{
				if (AKvPlayerController* KPC = Cast<AKvPlayerController>(PC)) KPC->StartOver();
			}
			else if (PC->WasInputKeyJustPressed(EKeys::Escape))
			{
				UKismetSystemLibrary::QuitGame(this, PC, EQuitPreference::Quit, false);
			}
		}
	}

	if (!Story)
	{
		if (UWorld* W = GetWorld()) Story = W->GetSubsystem<UKvStorySubsystem>();
	}

	const float DT = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;

	// Проявление считаем ДО всех ранних return. Иначе Esc в первые
	// секунды давал меню паузы на непроглядной черноте: DrawPause
	// рисовался, а затемнение — нет.
	UpdateStartFade(DT);
	// Снятие на нуле — правильно и для плавного угасания: Out в
	// DrawSubtitleBlock доходит до нуля ровно тогда же, когда таймер
	// до нуля, то есть последний видимый кадр имеет почти нулевую
	// альфу. Проверено расчётом по кадрам, а не на глаз.
	if (SubtitleTime > 0.f) { SubtitleTime -= DT; if (SubtitleTime <= 0.f) SubtitleText = FText::GetEmpty(); }
	if (ToastTime > 0.f) { ToastTime -= DT; if (ToastTime <= 0.f) ToastText = FText::GetEmpty(); }
	if (TaskDoneTime > 0.f) { TaskDoneTime -= DT; if (TaskDoneTime <= 0.f) TaskDoneText.Reset(); }
	if (ChapterTime > 0.f) { ChapterTime -= DT; if (ChapterTime <= 0.f) ChapterTitle = FText::GetEmpty(); }

	if (Story)
	{
		bJournalVisible = Story->IsJournalOpen();
	}

	// глазок: подтягиваем состояние, чтобы маска закрывалась плавно
	{
		AKvPeepholeActor* P = Cast<AKvPeepholeActor>(Peephole.Get());
		if (!P)
		{
			for (TActorIterator<AKvPeepholeActor> It(GetWorld()); It; ++It) { Peephole = *It; P = *It; break; }
		}
		const float Target = (P && P->IsLooking()) ? 1.f : 0.f;
		PeepholeAmount = FMath::FInterpTo(PeepholeAmount, Target, DT, 6.f);
	}

	if (bEndingShown)
	{
		DrawEnding();
		DrawStartFade();
		return;
	}

	// Пауза и концовка выходят из DrawHUD раньше, чем там рисуется
	// начальное затемнение. Нажатие Esc в первые секунды дало бы
	// меню паузы на чёрном фоне без единой подсказки, что происходит.
	// Поэтому проявление считается здесь же, до всех return.

	// Пауза: игра заморожена, и без надписи это выглядит как зависание.
	// Раньше Esc ставил SetGamePaused(true) и НИЧЕГО не рисовал.
	if (PlayerOwner && UGameplayStatics::IsGamePaused(this))
	{
		DrawPause();
		DrawStartFade();
		return;
	}

	// Сброс паузы: вне паузы DrawPause не вызывается вообще, и без этого
	// PauseAlpha остался бы в единице. Следующий Esc показал бы меню
	// уже полностью проявленным — переход пропал бы со второго раза.
	PauseAlpha = 0.f;
	LastPauseRealTime = 0.0;

	DrawPeepholeMask();

	// ФИНАЛЬНОЕ ПАДЕНИЕ: герой уже лежит на полу.
	// От трёх до трёх с половиной секунд (пока идёт задержка перед
	// карточкой концовки) HUD продолжал рисовать прицел в центре
	// экрана, часы, подсказку E и тосты — поверх накренённой камеры
	// и входящей в комнату фигуры. Это самый сильный кадр игры, и он
	// был залеплен интерфейсом от только что закончившейся игры.
	bool bDowned = false;
	if (APlayerController* PC = PlayerOwner)
	{
		if (const AKvCharacter* Chr = Cast<AKvCharacter>(PC->GetPawn()))
		{
			bDowned = Chr->IsInFinalFall();
		}
	}

	if (bDowned)
	{
		// оставляем только реплику: она говорит, что происходит
		DrawSubtitleBlock();
		DrawStartFade();
		return;
	}

	if (PeepholeAmount < 0.9f)
	{
		DrawCrosshair();
		DrawClock();
		DrawChapter();
		DrawSubtitleBlock();
		DrawPromptBlock();
		DrawToast();
		DrawTaskDone();
		// Зовём ВСЕГДА, а не только когда открыт: иначе панель успевает
		// проявиться, но не успевает угаснуть — на закрытии она
		// пропадала бы одним кадром, то есть ровно та беда, которую
		// эта плавность и должна убрать. Внутри есть ранний выход
		// по JournalAlpha, так что закрытый журнал ничего не рисует.
		DrawJournal();
	}

	DrawStartFade();
}

void AKvHud::DrawPause()
{
	if (!Canvas) return;

	// Реальное время, а не игровое: мир на паузе, GetDeltaSeconds() == 0,
	// и любая анимация по нему замерла бы ровно в первом кадре.
	// Метка вместо FApp::GetDeltaTime() — чтобы не тянуть Engine/Public
	// ради одной величины, и чтобы работало при любом FPS одинаково.
	const double NowReal = FPlatformTime::Seconds();
	const float RealDT = LastPauseRealTime > 0.0
		? FMath::Clamp(static_cast<float>(NowReal - LastPauseRealTime), 0.f, 0.1f)
		: 0.016f;
	LastPauseRealTime = NowReal;

	// 0.12 с на вход. Мгновенное включение читалось как «кадр дёрнулся»,
	// а не как «игра встала на паузу».
	PauseAlpha = FMath::FInterpTo(PauseAlpha, 1.f, RealDT, 16.f);
	const float PA = FMath::Clamp(PauseAlpha, 0.f, 1.f);

	// Затемнение поверх замороженного кадра
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f * PA), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;

	// Блок посадки считаем от РЕАЛЬНОЙ высоты: заголовок + 6 строк = 240 px.
	// При окне высотой 400 CY-120 давал заголовок в 80 px от верха, а
	// список уезжал за нижний край. Теперь блок центрируется целиком.
	const float BlockH = 268.f;
	const float Top = FMath::Max(24.f, CY - BlockH * 0.5f);

	DrawCentered(TEXT("ПАУЗА"), Top, FLinearColor(0.94f, 0.90f, 0.80f, PA), FontBig, 1.8f);

	// Строка M показывает СОСТОЯНИЕ, а не просто «звук»: в паузе игрок
	// нажимает M и должен видеть, что оно переключилось. Тост на паузе
	// не рисуется (DrawPause — отдельный экран), поэтому статус живёт
	// прямо здесь.
	FString SoundLine = TEXT("M — звук");
	if (UKvHorrorSubsystem* HS = GetWorld() ? GetWorld()->GetSubsystem<UKvHorrorSubsystem>() : nullptr)
	{
		SoundLine = HS->IsMuted() ? TEXT("M — звук выключен") : TEXT("M — звук включён");
	}

	// Управление: игрок не всегда помнит, что нажимал
	static const TCHAR* LinesStatic[] = {
		TEXT("W A S D — идти"),
		TEXT("Мышь — смотреть"),
		TEXT("E — взаимодействовать"),
		TEXT("Shift — бег"),
		TEXT("J — записи"),
	};
	const TCHAR* Lines[] = {
		LinesStatic[0], LinesStatic[1], LinesStatic[2], LinesStatic[3], LinesStatic[4],
		*SoundLine,
		TEXT("Esc — продолжить"),
	};
	float Y = Top + 80.f;
	for (const TCHAR* L : Lines)
	{
		DrawCentered(L, Y, FLinearColor(0.80f, 0.76f, 0.68f, 0.95f * PA), FontSmall, 1.f);
		Y += 28.f;
	}
}

void AKvHud::DrawCrosshair()
{
	if (!Canvas) return;

	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	const bool bOnTarget = !PromptText.IsEmpty();

	// Точка в центре: на пустом месте еле видна, на цели — ярче.
	const float DotA = bOnTarget ? 0.90f : 0.18f;
	DrawRect(FLinearColor(0.92f, 0.88f, 0.78f, DotA), CX - 1.5f, CY - 1.5f, 3.f, 3.f);

	// Кольцо захвата. Прицел, который никак не реагирует на то, что под
	// ним, — половина проблемы «не понимаю, можно ли тут нажать». Кольцо
	// раскрывается и светлеет на интерактивном объекте.
	//
	// AHUD::DrawRect умеет только прямоугольники, поэтому окружность
	// собирается из 20 коротких штрихов по кругу. Дёшево и без шрифтовых
	// глифов, которые могли бы не найтись в сборке.
	// Шаг по ВРЕМЕНИ, не по кадру. Было +0.06 за кадр: на 120 Гц кольцо
	// раскрывалось вдвое быстрее, чем на 60, и на 30 — вдвое медленнее.
	// Игрок с другим монитором видел другой отклик, а отклик прицела —
	// это ровно то, по чему судят о «шустрости» игры.
	// 0.16 с на полное раскрытие: быстро, но не мгновенно.
	const float OpenRate = GetWorld()->GetDeltaSeconds() / 0.16f;
	if (bOnTarget)
	{
		CrosshairOpen = FMath::Min(1.f, CrosshairOpen + OpenRate);
	}
	else
	{
		CrosshairOpen = FMath::Max(0.f, CrosshairOpen - OpenRate);
	}

	if (CrosshairOpen > 0.01f)
	{
		const int32 Segments = 20;
		const float Radius = FMath::Lerp(4.f, 11.f, CrosshairOpen);
		const float Alpha = 0.42f * CrosshairOpen;
		const FLinearColor C(0.90f, 0.82f, 0.62f, Alpha);

		for (int32 i = 0; i < Segments; ++i)
		{
			// 2*PI, а не TWO_PI: в 5.8 эта константа помечена deprecated, и на
			// ней ловится предупреждение сборки. PI в проекте уже используется.
			const float Ang = (2.f * PI / Segments) * i;
			const float SX = CX + FMath::Cos(Ang) * Radius;
			const float SY = CY + FMath::Sin(Ang) * Radius;
			DrawRect(C, SX - 1.f, SY - 1.f, 2.f, 2.f);
		}
	}

	// Тонкие «усики» по сторонам — классика жанра, читается в темноте
	// лучше любого другого прицела.
	if (bOnTarget)
	{
		const float Gap = 8.f;
		const float Len = 5.f;
		const float A = 0.5f * CrosshairOpen;
		const FLinearColor C(0.90f, 0.82f, 0.62f, A);
		DrawRect(C, CX - Gap - Len, CY - 1.f, Len, 2.f);
		DrawRect(C, CX + Gap,      CY - 1.f, Len, 2.f);
		DrawRect(C, CX - 1.f, CY - Gap - Len, 2.f, Len);
		DrawRect(C, CX - 1.f, CY + Gap,      2.f, Len);
	}
}

void AKvHud::DrawTaskDone()
{
	if (TaskDoneText.IsEmpty() || TaskDoneTime <= 0.f) return;

	// Выполненная задача до сих пор не давала никакой обратной связи:
	// галочка появлялась в журнале, который надо ещё открыть клавишей J.
	// Игрок делал правильное действие и не узнавал об этом — самая
	// обидная разновидность «непонятно, что делать».
	const float Elapsed = TaskDoneDuration - TaskDoneTime;
	const float In = FMath::Clamp(Elapsed / 0.2f, 0.f, 1.f);
	const float Out = FMath::Clamp(TaskDoneTime / 0.7f, 0.f, 1.f);
	const float A = FMath::SmoothStep(0.f, 1.f, FMath::Min(In, Out));

	// Слева, под часами: там же, где живёт время, — взгляд уже приучен
	// смотреть в этот угол, когда что-то меняется.
	const float X = 42.f;
	const float Y = 96.f;

	const FString Line = FString::Printf(TEXT("✓  %s"), *TaskDoneText);

	// Подложка, чтобы строка читалась на светлых обоях.
	float XL = 0.f, YL = 0.f;
	Canvas->StrLen(FontSmall, Line, XL, YL);
	DrawRect(FLinearColor(0.03f, 0.04f, 0.05f, 0.58f * A), X - 12.f, Y - 6.f, XL + 24.f, YL + 14.f);

	DrawText(Line, FLinearColor(0.62f, 0.78f, 0.62f, A), X, Y, FontSmall, 0.95f);

	// Тонкая полоса слева — маркер «это системное сообщение, не речь».
	DrawRect(FLinearColor(0.45f, 0.72f, 0.48f, A * 0.9f), X - 10.f, Y - 4.f, 2.f, YL + 10.f);
}

void AKvHud::DrawClock()
{
	if (!Story) return;

	const FString T = Story->GetClockText().ToString();

	// Проверка по ЗНАЧЕНИЮ, а не по строке. Строковая эвристика на
	// «:7» ложно срабатывала бы на нормальном «23:07».
	//
	// ClockMinutes хранит минуты от полуночи и ограничен 23*60+67 = 1447.
	// GetClockText при значении больше суток-по-часам НЕ делит на 60:
	// он берёт час 23 и показывает остаток как минуты, то есть 67.
	// Значит невозможное время начинается с 23:60, а не с «%60 >= 60» —
	// 1447 % 60 даёт 7, и такая проверка не поймала бы ничего никогда.
	const bool bImpossible = Story->GetClockMinutes() > 23 * 60 + 59;

	// ЧАСЫ ДОЛЖНЫ ВЫДАВАТЬ СЕБЯ.
	// «23:67» — центральная зацепка сюжета, но на экране это просто
	// мелкий текст в углу серым по серому. Игрок читает время по
	// привычке и не замечает невозможного.
	//
	// Как только минуты уходят за 60, часы начинают мелко дрожать и
	// пульсировать в тёплый цвет. Никакого текста, никаких стрелок —
	// только то, что «цифры не стоят на месте». Это ровно то чувство,
	// которое должно возникнуть: прибор врёт, и он это знает.
	const float DT2 = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	const float TargetJitter = bImpossible ? 1.f : 0.f;
	ClockJitter = FMath::FInterpTo(ClockJitter, TargetJitter, DT2, 3.f);

	if (ClockJitter > 0.01f)
	{
		ClockJitterPhase += DT2 * (7.f + ClockJitter * 6.f);
	}

	const float JX = FMath::Sin(ClockJitterPhase * 1.7f) * ClockJitter * 1.1f;
	const float JY = FMath::Sin(ClockJitterPhase * 2.3f + 1.2f) * ClockJitter * 0.8f;
	const float Pulse = 0.72f + 0.20f * ClockJitter * (0.5f + 0.5f * FMath::Sin(ClockJitterPhase * 0.9f));

	// Цвет уходит в ржавый, когда время невозможное.
	const FLinearColor Normal(0.88f, 0.80f, 0.62f, Pulse);
	const FLinearColor Wrong (0.86f, 0.42f, 0.34f, Pulse);
	const FLinearColor C(
		FMath::Lerp(Normal.R, Wrong.R, ClockJitter),
		FMath::Lerp(Normal.G, Wrong.G, ClockJitter),
		FMath::Lerp(Normal.B, Wrong.B, ClockJitter),
		Pulse);

	DrawText(T, C, 34.f + JX, Canvas->ClipY - 56.f + JY, FontSmall, 1.15f);
}

void AKvHud::DrawChapter()
{
	if (ChapterTitle.IsEmpty() || ChapterTime <= 0.f) return;

	// Карточка главы жила НА ВЫХОДЕ: альфа падала только в последние 1.2 с,
	// а появлялась она мгновенно, в полную силу. Название «До полуночи»
	// просто возникало поверх кадра — как вылетевший баг, а не как титр.
	//
	// Теперь симметрично: 0.9 с на проявление, 1.2 с на угасание.
	const float Elapsed = ChapterDuration - ChapterTime;
	const float In = FMath::Clamp(Elapsed / 0.9f, 0.f, 1.f);
	const float Out = FMath::Clamp(ChapterTime / 1.2f, 0.f, 1.f);
	// Сглаживание: линейный вход-выход выглядит как ползунок, а не как кино.
	const float A = FMath::SmoothStep(0.f, 1.f, FMath::Min(In, Out));

	// Титр поднимается на пару пикселей пока проявляется — очень мягкий
	// подъём, но именно он читается как «появление», а не «включение».
	const float Y = Canvas->ClipY * 0.14f + FMath::Lerp(6.f, 0.f, In);

	DrawCentered(ChapterName.ToUpper(), Y - 26.f, FLinearColor(0.72f, 0.62f, 0.44f, A * 0.85f), FontSmall, 0.9f);
	DrawCentered(ChapterTitle.ToString(), Y, FLinearColor(0.95f, 0.91f, 0.82f, A), FontBig, 1.35f);

	// Тонкая линия под названием — тот самый «дорогой» штрих.
	const float LineW = 120.f * A;
	DrawRect(FLinearColor(0.72f, 0.62f, 0.44f, A * 0.55f),
		Canvas->ClipX * 0.5f - LineW * 0.5f, Y + 34.f, LineW, 1.f);
}

void AKvHud::DrawSubtitleBlock()
{
	if (SubtitleText.IsEmpty()) return;

	// Масштаб субтитра задаётся здесь один раз и используется и в переносе,
	// и в отрисовке. Раньше перенос шёл с 1.0, а рисовалось 1.15 — строки
	// были на 15% шире, чем считал WrapText, и на узком окне уезжали за край.
	const float SubScale = 1.15f;
	const float MaxW = FMath::Min(820.f, Canvas->ClipX * 0.78f);
	const FString S = WrapText(SubtitleText.ToString(), MaxW, SubScale);

	// Блок прижат ко НИЗУ, а не к проценту высоты: при маленьком окне
	// (900x500, оконный режим) Y=80% + две строки уезжали за край экрана.
	// Считаем высоту заранее и поднимаем блок вверх от отступа.
	TArray<FString> Lines;
	S.ParseIntoArray(Lines, TEXT("\n"), false);
	const float LineH = 52.f;
	const float BlockH = FMath::Max(1, Lines.Num()) * LineH;

	const float CX = Canvas->ClipX * 0.5f;
	const float Y = FMath::Max(Canvas->ClipY * 0.62f, Canvas->ClipY - 96.f - BlockH);

	// СУБТИТР БЫЛ ЕДИНСТВЕННЫМ ЭЛЕМЕНТОМ БЕЗ ПЕРЕХОДА.
	// Тост, задача, глава и подсказка E уже проявлялись и угасали —
	// а реплика, то есть самый важный текст в игре, включалась и
	// выключалась одним кадром. На фоне плавного остального это
	// читается как сбой отрисовки.
	//
	// Проявление 0.22 с, угасание 0.45 с. Угасание длиннее, потому что
	// исчезновение текста глаз замечает хуже, чем появление: короткий
	// выход выглядит как «строка пропала», длинный — как «договорил».
	const float Elapsed = SubtitleDuration - SubtitleTime;
	const float In = FMath::Clamp(Elapsed / 0.22f, 0.f, 1.f);
	const float Out = FMath::Clamp(SubtitleTime / 0.45f, 0.f, 1.f);
	const float A = FMath::SmoothStep(0.f, 1.f, FMath::Min(In, Out));

	// И на два пикселя снизу вверх: движение читается как «реплика
	// прозвучала», а не как «текст оказался на экране».
	const float SlideY = Y + FMath::Lerp(6.f, 0.f, In);

	DrawWrappedText(S, CX, SlideY, MaxW, FLinearColor(0.93f, 0.90f, 0.84f, A), SubScale, true, SubtitleItalic);
}

void AKvHud::DrawPromptBlock()
{
	// Подсказка возникала и пропадала одним кадром. Когда игрок ведёт
	// мышью по комнате, прицел цепляет объекты и отпускает их десятки раз
	// в секунду — и текст мигал, как неисправная лампочка. Проявление
	// и угасание по 0.12 с убирают мигание полностью.
	const float Target = PromptText.IsEmpty() ? 0.f : 1.f;
	PromptAlpha = FMath::FInterpTo(PromptAlpha, Target, GetWorld()->GetDeltaSeconds(), 14.f);

	if (PromptAlpha <= 0.02f) return;

	const float Y = Canvas->ClipY * 0.66f;
	const FString S = FString::Printf(TEXT("E — %s"), *PromptText.ToString().ToUpper());
	DrawCentered(S, Y, FLinearColor(0.86f, 0.78f, 0.58f, 0.95f * PromptAlpha), FontSmall, 1.f);
}

void AKvHud::DrawToast()
{
	if (ToastText.IsEmpty()) return;

	// Тост не затухал: текст висел ровно в полную силу и в последнем кадре
	// просто исчезал. Такой «обрыв» глаз ловит сразу, а стоит он дёшево:
	// проявление 0.25 с, угасание 0.6 с, сглаживание — и он читается
	// как сообщение, а не как выключенный слой.
	const float Elapsed = ToastDuration - ToastTime;
	const float In = FMath::Clamp(Elapsed / 0.25f, 0.f, 1.f);
	const float Out = FMath::Clamp(ToastTime / 0.6f, 0.f, 1.f);
	const float A = FMath::SmoothStep(0.f, 1.f, FMath::Min(In, Out)) * 0.9f;

	// Чуть всплывает при появлении — движение читается как «пришло».
	const float Y = Canvas->ClipY * 0.22f - FMath::Lerp(4.f, 0.f, In);
	DrawCentered(ToastText.ToString(), Y, FLinearColor(0.85f, 0.76f, 0.55f, A), FontSmall, 1.f);
}

void AKvHud::DrawJournal()
{
	if (!Story) return;

	// Журнал по J включался и выключался одним кадром: панель просто
	// возникала поперёк экрана. В игре, где всё остальное проявляется,
	// это самый заметный «программный» элемент.
	// 0.14 с на вход, 0.10 с на выход — журнал нужен быстро, это
	// инструмент, а не кинематографический элемент.
	const float JDT = GetWorld() ? GetWorld()->GetDeltaSeconds() : 0.016f;
	JournalAlpha = FMath::FInterpTo(JournalAlpha, bJournalVisible ? 1.f : 0.f, JDT, 18.f);
	if (JournalAlpha <= 0.01f) return;
	const float JA = FMath::Clamp(JournalAlpha, 0.f, 1.f);

	const float W = 360.f;
	const float X = Canvas->ClipX - W - 40.f;
	const float Y = 60.f;

	// Строки задач переносятся, а не уезжают за панель.
	// «Закрыть дверь спальни и смотреть в зеркало» при шрифте 0.95 — это
	// 295 px при доступных 324: впритык, и любой шрифт шире штатного
	// выносил хвост за край панели. Теперь ширина общая с WrapText.
	const float InnerW = W - 36.f;
	const float LineH = 26.f;

	// Строки собираем ОДИН раз: текст, цвет и отступ продолжения.
	TArray<FString> RowText;
	TArray<FLinearColor> RowColor;
	for (const FKvTask& T : Story->GetTasks())
	{
		if (T.bHidden) continue;

		const TCHAR* Bullet = T.bDone ? TEXT("×") : TEXT("◦");
		const FString Raw = FString::Printf(TEXT("%s %s"), Bullet, *T.Text.ToString());
		TArray<FString> Wrapped;
		WrapText(Raw, InnerW, 0.95f).ParseIntoArray(Wrapped, TEXT("\n"), false);

		for (int32 i = 0; i < Wrapped.Num(); ++i)
		{
			// Продолжение перенесённой строки выравниваем под текст, а не под маркер.
			RowText.Add(i == 0 ? Wrapped[i] : FString::Printf(TEXT("    %s"), *Wrapped[i]));
			RowColor.Add(T.bDone ? Dim : Ink);
		}
	}

	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f * JA), X, Y, W,
		56.f + FMath::Max(1, RowText.Num()) * LineH + 16.f);
	DrawText(TEXT("ЗАПИСИ"), FLinearColor(Brass.R, Brass.G, Brass.B, Brass.A * JA), X + 20.f, Y + 14.f, FontSmall, 0.95f);

	float LY = Y + 46.f;
	for (int32 i = 0; i < RowText.Num(); ++i)
	{
		const FLinearColor RC = RowColor[i];
		DrawText(RowText[i], FLinearColor(RC.R, RC.G, RC.B, RC.A * JA), X + 20.f, LY, FontSmall, 0.95f);
		LY += LineH;
	}
}

void AKvHud::DrawPeepholeMask()
{
	if (PeepholeAmount <= 0.01f) return;

	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	const float R = FMath::Min(CX, CY) * 0.92f;
	const float A = PeepholeAmount;

	// четыре полосы вокруг круга: простая и надёжная маска без пост-процесса
	const FLinearColor Black(0.f, 0.f, 0.f, A);
	DrawRect(Black, 0.f, 0.f, Canvas->ClipX, CY - R);
	DrawRect(Black, 0.f, CY + R, Canvas->ClipX, Canvas->ClipY - (CY + R));
	DrawRect(Black, 0.f, CY - R, CX - R, R * 2.f);
	DrawRect(Black, CX + R, CY - R, Canvas->ClipX - (CX + R), R * 2.f);

	// МЯГКАЯ ОКАНТОВКА: 26 колец с нарастающей непрозрачностью.
	// Раньше было 5 горизонтальных штрихов — то есть граница круга
	// состояла из пяти ступенек и читалась как лесенка. На глазке,
	// где игрок смотрит в центр экрана несколько секунд, это заметно.
	//
	// Кольцо собирается из коротких прямоугольников по окружности
	// (AHUD::DrawRect не умеет окружностей): 20 колец по 24 сегмента.
	// 480 квадов — один батч Canvas (одинаковый тайл, отличаются только
	// вершинные цвета), то есть один draw call.
	for (int32 Ring = 0; Ring < 20; ++Ring)
	{
		// от R+8 (полностью прозрачно) внутрь до R (полная заливка)
		const float T = static_cast<float>(Ring) / 19.f;
		const float RR = FMath::Lerp(R + 8.f, R, T);
		const float RingA = A * (0.03f + T * 0.10f);
		const FLinearColor C(0.f, 0.f, 0.f, FMath::Min(1.f, RingA));

		const int32 Seg = 24;
		const float Step = 2.f * PI / Seg;
		// Длина дуги с запасом: соседние сегменты должны перекрываться,
		// иначе между ними появятся просветы.
		const float SegLen = FMath::Max(3.f, (2.f * PI * RR / Seg) * 1.9f);

		for (int32 i = 0; i < Seg; ++i)
		{
			const float Ang = Step * i;
			const float PX = CX + FMath::Cos(Ang) * RR;
			const float PY = CY + FMath::Sin(Ang) * RR;
			DrawRect(C, PX - SegLen * 0.5f, PY - SegLen * 0.5f, SegLen, SegLen);
		}
	}
}

void AKvHud::DrawEnding()
{
	const float CY = Canvas->ClipY * 0.5f;

	// Медленное погружение в чёрное: 1.8 секунды. Карточка проявляется
	// вслед за ним, а не вместе — иначе игрок читает текст, пока картинка
	// ещё не ушла, и оба слоя борются за внимание.
	EndingFade = FMath::Min(1.f, EndingFade + GetWorld()->GetDeltaSeconds() / 1.8f);
	const float Fade = FMath::SmoothStep(0.f, 1.f, EndingFade);
	// Текст начинает проявляться после 60% затемнения.
	const float TextA = FMath::SmoothStep(0.f, 1.f, FMath::Clamp((EndingFade - 0.6f) / 0.4f, 0.f, 1.f));

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.985f * Fade), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

	if (TextA <= 0.01f) return;

	FString Title = TEXT("Петля");
	FString Body = TEXT("Ты вышел. И вернулся. Дверь 67 снова заперта изнутри, а на кухне часы опять показывают 23:67. Вера так и не вернулась — потому что её никогда не теряли. Её оставили.");

	if (EndingKind == EKvEnding::Dark)
	{
		Title = TEXT("Темнота");
		Body = TEXT("Ты лёг на чужую кровать. Свет погас сам. Утром в квартире 67 не было никого — только две чашки на кухне и открытая дверь в спальню.");
	}
	else if (EndingKind == EKvEnding::Vera)
	{
		Title = TEXT("Вера");
		Body = TEXT("Дверь закрыта, свет погас, ты смотришь — и в зеркале наконец не ты. Вера уходит по коридору в свою комнату. Часы показывают 23:68. Впервые за восемь лет они идут дальше.");
	}

	DrawCentered(TEXT("КОНЦОВКА"), CY - 150.f, FLinearColor(0.62f, 0.54f, 0.38f, 0.9f * TextA), FontSmall, 0.9f);
	DrawCentered(Title, CY - 106.f, FLinearColor(0.96f, 0.92f, 0.84f, TextA), FontBig, 1.9f);

	const FString Wrapped = WrapText(Body, 620.f, 1.f);
	TArray<FString> Lines;
	Wrapped.ParseIntoArray(Lines, TEXT("\n"), false);
	float LY = CY - 40.f;
	for (const FString& L : Lines)
	{
		DrawCentered(L, LY, FLinearColor(0.80f, 0.77f, 0.71f, 0.95f * TextA), FontSmall, 1.f);
		LY += 26.f;
	}

	// Подсказки прижимаем к НИЗУ экрана, а не к центру: при окне 900x500
	// CY+226 = 476 при высоте 500 — текст упирался в самый край и обрезался.
	// Теперь гарантированно 26 и 58 px от низа.
	DrawCentered(TEXT("Enter — пройти снова      Esc — выход"),
		Canvas->ClipY - 58.f, FLinearColor(0.55f, 0.50f, 0.40f, 0.85f * TextA), FontSmall, 0.95f);
	DrawCentered(TEXT("Вертикальный срез на Unreal Engine 5.8. Полная игра — дальше."),
		Canvas->ClipY - 26.f, FLinearColor(0.36f, 0.33f, 0.27f, 0.8f * TextA), FontSmall, 0.85f);
}

void AKvHud::DrawCentered(const FString& Text, float Y, const FLinearColor& Color, class UFont* Font, float Scale)
{
	if (!Canvas || !Font) return;
	float XL = 0.f, YL = 0.f;
	Canvas->StrLen(Font, Text, XL, YL);
	DrawText(Text, Color, Canvas->ClipX * 0.5f - XL * Scale * 0.5f, Y, Font, Scale);
}

void AKvHud::DrawWrappedText(const FString& Text, float X, float Y, float MaxWidth, const FLinearColor& Color, float Scale, bool bCenter, bool bItalic)
{
	TArray<FString> Lines;
	Text.ParseIntoArray(Lines, TEXT("\n"), false);
	float LY = Y;
	for (const FString& L : Lines)
	{
		float XL = 0.f, YL = 0.f;
		Canvas->StrLen(FontSmall, L, XL, YL);

		// Страховка: WrapText считает ширину по средней ширине символа, а в
		// шрифте есть «Ш», «Ж» и «—». Если строка всё-таки не влезла в
		// MaxWidth, поджимаем её масштаб. Раньше MaxWidth принимался и
		// выбрасывался через (void) — длинная строка просто уезжала за край.
		float S = Scale;
		if (MaxWidth > 0.f && XL > 0.01f)
		{
			// Нижняя граница 0.75: лучше слегка выйти за край, чем отдать
			// игроку нечитаемую строку. Поджатие на 15–25% глаз не видит,
			// а на 50% — уже видит и считает багом вёрстки.
			const float Fit = FMath::Max(0.75f, MaxWidth / XL);
			if (Fit < S) S = Fit;
		}

		const float W = XL * S;
		const float LX = bCenter ? X - W * 0.5f : X;

		if (bItalic)
		{
			// FCanvasTextItem умеет курсив через Style, у старого AHUD::DrawText
			// такого параметра нет вовсе — поэтому раньше флаг молча терялся.
			FCanvasTextItem Item(FVector2D(LX, LY), FText::FromString(L), FontSmall, Color);
			Item.Scale = FVector2D(S, S);
			Item.bCentreX = false;
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Item.Style = EFontDrawStyle::Italic;
			Canvas->DrawItem(Item);
		}
		else
		{
			DrawText(L, Color, LX, LY, FontSmall, S);
		}
		LY += (YL + 6.f) * S;
	}
}

FString AKvHud::WrapText(const FString& In, float MaxWidth, float Scale) const
{
	// Ширина одного символа МАСШТАБИРУЕТСЯ вместе со шрифтом. Раньше Scale
	// был заглушкой, и перенос считался всегда под множитель 1.0: текст,
	// нарисованный в 1.15, вылезал за MaxWidth примерно на 15%.
	const float CharW = 7.4f * FMath::Max(0.1f, Scale);
	const int32 MaxChars = FMath::Max(6, FMath::FloorToInt(MaxWidth / CharW));
	TArray<FString> Words;
	In.ParseIntoArray(Words, TEXT(" "), true);

	FString Out;
	FString Line;
	for (const FString& W : Words)
	{
		if (Line.Len() + W.Len() + 1 > MaxChars)
		{
			Out += Line + TEXT("\n");
			Line = W;
		}
		else
		{
			if (!Line.IsEmpty()) Line += TEXT(" ");
			Line += W;
		}
	}
	Out += Line;
	return Out;
}
