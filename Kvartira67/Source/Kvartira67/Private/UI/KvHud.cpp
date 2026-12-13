#include "UI/KvHud.h"
#include "Horror/KvPeepholeActor.h"
#include "Subsystems/KvStorySubsystem.h"
#include "Subsystems/KvHorrorSubsystem.h"
#include "Core/KvCharacter.h"

#include "Engine/Canvas.h"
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

void AKvHud::SetPrompt(const FText& Text)
{
	PromptText = Text;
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
}

void AKvHud::HideEndingCard()
{
	bEndingShown = false;
	EndingKind = EKvEnding::None;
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
	if (SubtitleTime > 0.f) { SubtitleTime -= DT; if (SubtitleTime <= 0.f) SubtitleText = FText::GetEmpty(); }
	if (ToastTime > 0.f) { ToastTime -= DT; if (ToastTime <= 0.f) ToastText = FText::GetEmpty(); }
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
		return;
	}

	// Пауза: игра заморожена, и без надписи это выглядит как зависание.
	// Раньше Esc ставил SetGamePaused(true) и НИЧЕГО не рисовал.
	if (PlayerOwner && UGameplayStatics::IsGamePaused(this))
	{
		DrawPause();
		return;
	}

	DrawPeepholeMask();

	if (PeepholeAmount < 0.9f)
	{
		DrawCrosshair();
		DrawClock();
		DrawChapter();
		DrawSubtitleBlock();
		DrawPromptBlock();
		DrawToast();
		if (bJournalVisible) DrawJournal();
	}
}

void AKvHud::DrawPause()
{
	if (!Canvas) return;

	// Затемнение поверх замороженного кадра
	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.72f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;

	DrawCentered(TEXT("ПАУЗА"), CY - 120.f, FLinearColor(0.94f, 0.90f, 0.80f, 1.f), FontBig, 1.8f);

	// Управление: игрок не всегда помнит, что нажимал
	static const TCHAR* Lines[] = {
		TEXT("W A S D — идти"),
		TEXT("Мышь — смотреть"),
		TEXT("E — взаимодействовать"),
		TEXT("J — записи"),
		TEXT("M — звук"),
		TEXT("Esc — продолжить"),
	};
	float Y = CY - 40.f;
	for (const TCHAR* L : Lines)
	{
		DrawCentered(L, Y, FLinearColor(0.80f, 0.76f, 0.68f, 0.95f), FontSmall, 1.f);
		Y += 28.f;
	}
}

void AKvHud::DrawCrosshair()
{
	const float CX = Canvas->ClipX * 0.5f;
	const float CY = Canvas->ClipY * 0.5f;
	const float A = PromptText.IsEmpty() ? 0.20f : 0.55f;
	DrawRect(FLinearColor(0.92f, 0.88f, 0.78f, A), CX - 2.f, CY - 2.f, 4.f, 4.f);
}

void AKvHud::DrawClock()
{
	if (!Story) return;
	const FString T = Story->GetClockText().ToString();
	DrawText(T, FLinearColor(0.88f, 0.80f, 0.62f, 0.72f), 34.f, Canvas->ClipY - 56.f, FontSmall, 1.15f);
}

void AKvHud::DrawChapter()
{
	if (ChapterTitle.IsEmpty() || ChapterTime <= 0.f) return;
	const float A = FMath::Clamp(ChapterTime / 1.2f, 0.f, 1.f);
	const float Y = Canvas->ClipY * 0.14f;

	DrawCentered(TEXT("ГЛАВА ПЕРВАЯ"), Y - 26.f, FLinearColor(0.72f, 0.62f, 0.44f, A * 0.85f), FontSmall, 0.9f);
	DrawCentered(ChapterTitle.ToString(), Y, FLinearColor(0.95f, 0.91f, 0.82f, A), FontBig, 1.35f);
}

void AKvHud::DrawSubtitleBlock()
{
	if (SubtitleText.IsEmpty()) return;

	const float MaxW = FMath::Min(820.f, Canvas->ClipX * 0.78f);
	const FString S = WrapText(SubtitleText.ToString(), MaxW, 1.f);

	// Блок прижат ко НИЗУ, а не к проценту высоты: при маленьком окне
	// (900x500, оконный режим) Y=80% + две строки уезжали за край экрана.
	// Считаем высоту заранее и поднимаем блок вверх от отступа.
	TArray<FString> Lines;
	S.ParseIntoArray(Lines, TEXT("\n"), false);
	const float LineH = 52.f;
	const float BlockH = FMath::Max(1, Lines.Num()) * LineH;

	const float CX = Canvas->ClipX * 0.5f;
	const float Y = FMath::Max(Canvas->ClipY * 0.62f, Canvas->ClipY - 96.f - BlockH);

	DrawWrappedText(S, CX, Y, MaxW, FLinearColor(0.93f, 0.90f, 0.84f, 1.f), 1.15f, true, SubtitleItalic);
}

void AKvHud::DrawPromptBlock()
{
	if (PromptText.IsEmpty()) return;

	const float Y = Canvas->ClipY * 0.66f;
	const FString S = FString::Printf(TEXT("E — %s"), *PromptText.ToString().ToUpper());
	DrawCentered(S, Y, FLinearColor(0.86f, 0.78f, 0.58f, 0.95f), FontSmall, 1.f);
}

void AKvHud::DrawToast()
{
	if (ToastText.IsEmpty()) return;
	const float Y = Canvas->ClipY * 0.22f;
	const FString S = ToastText.ToString();
	DrawCentered(S, Y, FLinearColor(0.85f, 0.76f, 0.55f, 0.9f), FontSmall, 1.f);
}

void AKvHud::DrawJournal()
{
	if (!Story) return;

	const float W = 360.f;
	const float X = Canvas->ClipX - W - 40.f;
	const float Y = 60.f;

	// Высота панели считается по ВИДИМЫМ задачам: раньше бралось общее число,
	// и если задача скрыта (bHidden), внизу висела пустая полоса.
	int32 VisibleCount = 0;
	for (const FKvTask& T : Story->GetTasks())
	{
		if (!T.bHidden) ++VisibleCount;
	}

	DrawRect(FLinearColor(0.02f, 0.02f, 0.03f, 0.72f), X, Y, W, 56.f + VisibleCount * 26.f + 16.f);
	DrawText(TEXT("ЗАПИСИ"), Brass, X + 20.f, Y + 14.f, FontSmall, 0.95f);

	float LY = Y + 46.f;
	for (const FKvTask& T : Story->GetTasks())
	{
		if (T.bHidden) continue;
		const FLinearColor C = T.bDone ? Dim : Ink;
		const TCHAR* Bullet = T.bDone ? TEXT("×") : TEXT("◦");
		const FString Line = FString::Printf(TEXT("%s %s"), Bullet, *T.Text.ToString());
		DrawText(Line, C, X + 20.f, LY, FontSmall, 0.95f);
		LY += 26.f;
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

	// мягкая окантовка
	for (int i = 0; i < 5; ++i)
	{
		const float RR = R - i * 7.f;
		const FLinearColor C(0.f, 0.f, 0.f, A * (0.12f + i * 0.03f));
		DrawRect(C, CX - RR, CY - RR, RR * 2.f, 1.f);
		DrawRect(C, CX - RR, CY + RR, RR * 2.f, 1.f);
	}
}

void AKvHud::DrawEnding()
{
	const float CY = Canvas->ClipY * 0.5f;

	DrawRect(FLinearColor(0.f, 0.f, 0.f, 0.985f), 0.f, 0.f, Canvas->ClipX, Canvas->ClipY);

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

	DrawCentered(TEXT("КОНЦОВКА"), CY - 150.f, FLinearColor(0.62f, 0.54f, 0.38f, 0.9f), FontSmall, 0.9f);
	DrawCentered(Title, CY - 106.f, FLinearColor(0.96f, 0.92f, 0.84f, 1.f), FontBig, 1.9f);

	const FString Wrapped = WrapText(Body, 620.f, 1.f);
	TArray<FString> Lines;
	Wrapped.ParseIntoArray(Lines, TEXT("\n"), false);
	float LY = CY - 40.f;
	for (const FString& L : Lines)
	{
		DrawCentered(L, LY, FLinearColor(0.80f, 0.77f, 0.71f, 0.95f), FontSmall, 1.f);
		LY += 26.f;
	}

	DrawCentered(TEXT("Enter — пройти снова      Esc — выход"), CY + 190.f, FLinearColor(0.55f, 0.50f, 0.40f, 0.85f), FontSmall, 0.95f);
	DrawCentered(TEXT("Вертикальный срез на Unreal Engine 5.8. Полная игра — дальше."), CY + 226.f, FLinearColor(0.36f, 0.33f, 0.27f, 0.8f), FontSmall, 0.85f);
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

		const float W = XL * Scale;
		const float LX = bCenter ? X - W * 0.5f : X;

		if (bItalic)
		{
			// FCanvasTextItem умеет курсив через Style, у старого AHUD::DrawText
			// такого параметра нет вовсе — поэтому раньше флаг молча терялся.
			FCanvasTextItem Item(FVector2D(LX, LY), FText::FromString(L), FontSmall, Color);
			Item.Scale = FVector2D(Scale, Scale);
			Item.bCentreX = false;
			Item.EnableShadow(FLinearColor(0.f, 0.f, 0.f, 0.85f));
			Item.Style = EFontDrawStyle::Italic;
			Canvas->DrawItem(Item);
		}
		else
		{
			DrawText(L, Color, LX, LY, FontSmall, Scale);
		}
		LY += (YL + 6.f) * Scale;
	}
	(void)MaxWidth;
}

FString AKvHud::WrapText(const FString& In, float MaxWidth, float Scale) const
{
	(void)Scale;
	const int32 MaxChars = FMath::Max(18, FMath::FloorToInt(MaxWidth / 7.4f));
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
