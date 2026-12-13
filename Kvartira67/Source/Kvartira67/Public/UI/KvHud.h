#pragma once

#include "CoreMinimal.h"
#include "GameFramework/HUD.h"
#include "Core/KvTypes.h"
#include "KvHud.generated.h"

class UKvStorySubsystem;

/**
 * HUD рисуется кодом (Canvas), без UMG-ассетов: проект запускается «как есть»,
 * ещё до того как появятся шрифты и виджеты.
 *
 * Часы в углу, субтитр снизу, точка-прицел и подсказка E, дневник справа,
 * круглая виньетка глазка и финальная карточка.
 */
UCLASS()
class KVARTIRA67_API AKvHud : public AHUD
{
	GENERATED_BODY()

public:
	AKvHud();

	virtual void DrawHUD() override;

	// --- API сюжета ---
	void ShowSubtitle(const FText& Text, float Duration, bool bItalic = false);
	void ShowToast(const FText& Text, float Duration = 2.2f);
	void SetPrompt(const FText& Text);
	void ShowChapterCard(const FText& Title, float Duration);
	void ShowEndingCard(EKvEnding Ending);
	void HideEndingCard();

	/** Наклоняется к 1, пока игрок у глазка — рисуется круглая маска. */
	void SetPeepholeAmount(float Amount) { PeepholeAmount = Amount; }

	void SetJournalVisible(bool bVisible) { bJournalVisible = bVisible; }
	bool IsEndingShown() const { return bEndingShown; }

	/**
	 * Заголовок главы в титре. Раньше он был жёстко зашит словом
	 * «ГЛАВА ПЕРВАЯ» и не менялся никогда, хотя сюжет проходит пять
	 * глав: Пробуждение, Первый стук, Глазок, Зеркало, Финал.
	 *
	 * В public, а не в protected: зовётся из AKvPlayerController.
	 */
	/** Перезапустить затемнение с чёрного экрана (рестарт, новая игра). */
	UFUNCTION(BlueprintCallable) void RestartStartFade();

	UFUNCTION(BlueprintCallable) void SetChapterSubtitle(const FString& InChapterName);

	/**
	 * Короткая вспышка в правом верхнем углу: «задача выполнена».
	 * До неё выполненная задача не давала НИКАКОЙ обратной связи —
	 * галочка появлялась только в журнале, который надо ещё открыть.
	 *
	 * В public: зовётся из AKvPlayerController.
	 */
	UFUNCTION(BlueprintCallable) void ShowTaskDone(const FString& TaskText);

protected:
	void DrawCrosshair();
	void DrawClock();
	void DrawSubtitleBlock();
	void DrawPromptBlock();
	void DrawJournal();
	void DrawPeepholeMask();
	/** Расчёт начального затемнения. Зовётся ДО всех ранних return в DrawHUD. */
	void UpdateStartFade(float DeltaSeconds);
	/** Полноэкранная чернота поверх всего: рисуется в каждой точке выхода DrawHUD. */
	void DrawStartFade();
	void DrawEnding();
	/** Экран паузы: без него Esc просто замораживал картинку без единой надписи. */
	void DrawPause();
	void DrawToast();
	void DrawTaskDone();
	void DrawChapter();


	void DrawCentered(const FString& Text, float Y, const FLinearColor& Color, class UFont* Font, float Scale = 1.f);

	void DrawWrappedText(const FString& Text, float X, float Y, float MaxWidth, const FLinearColor& Color, float Scale = 1.f, bool bCenter = false, bool bItalic = false);
	FString WrapText(const FString& In, float MaxWidth, float Scale) const;

	UPROPERTY() UKvStorySubsystem* Story = nullptr;
	UPROPERTY() TWeakObjectPtr<AActor> Peephole;

	FText SubtitleText;
	FText ToastText;
	FText PromptText;
	FText ChapterTitle;

	float SubtitleTime = 0.f;
	float SubtitleDuration = 0.f;
	/** Курсив для «голоса» из-за стены: раньше флаг принимался и терялся. */
	bool SubtitleItalic = false;
	/** Раскрытие кольца прицела на цели: 0 — пусто, 1 — захват. */
	float CrosshairOpen = 0.f;
	/** Прозрачность подсказки E: сглаживает мигание при ведении прицела. */
	float PromptAlpha = 0.f;
	float ToastTime = 0.f;
	float ToastDuration = 0.f;
	float ChapterTime = 0.f;
	float ChapterDuration = 0.f;

	// Всплывающая отметка выполненной задачи.
	/**
	 * Проявление финальной карточки. До этого чёрный экран обрушивался
	 * одним кадром — резкий обрыв из игры в табличку. Финальный титр
	 * обязан быть медленным, иначе он не читается как завершение.
	 */
	float EndingFade = 0.f;

	/**
	 * Затемнение на старте. Игра открывалась сразу готовой картинкой:
	 * игрок мгновенно видел спальню, прицел и часы, хотя герой «приходит
	 * в себя» ещё пять секунд. Первый кадр должен быть чёрным и медленно
	 * расходиться, как в кино. Заодно это прячет первый прогрев шейдеров
	 * и загрузку, которые иначе видны как рывок.
	 */
	float StartFade = 1.f;
	/** Сколько секунд держим полную черноту перед проявлением. */
	float StartFadeHold = 0.9f;

	/** С какого момента считаем проявление (0 — ещё не запускали). */
	float StartFadeClock = 0.f;
	bool bStartFadeActive = true;

	/** Название текущей главы для надписи над титром. */
	FString ChapterName = TEXT("Глава первая");
	FString TaskDoneText;
	float TaskDoneTime = 0.f;
	float TaskDoneDuration = 0.f;
	float PeepholeAmount = 0.f;

	bool bJournalVisible = false;
	/** Плавность журнала: панель вспыхивала и пропадала одним кадром. */
	float JournalAlpha = 0.f;
	/**
	 * Проявление экрана паузы. Включался мгновенно на 0.72 чёрного —
	 * резкий обрыв из живого кадра в меню. Считается по РЕАЛЬНОМУ
	 * времени, потому что на паузе игровое стоит в нуле.
	 */
	float PauseAlpha = 0.f;
	double LastPauseRealTime = 0.0;

	/** Фаза дрожания часов. Растёт только когда время невозможное. */
	float ClockJitterPhase = 0.f;
	/** Текущая тряска часов в пикселях, сглаженная. */
	float ClockJitter = 0.f;
	bool bEndingShown = false;
	EKvEnding EndingKind = EKvEnding::None;

	// цвета среза
	FLinearColor Ink = FLinearColor(0.91f, 0.87f, 0.78f, 1.f);
	FLinearColor Brass = FLinearColor(0.79f, 0.63f, 0.35f, 1.f);
	FLinearColor Dim = FLinearColor(0.55f, 0.51f, 0.43f, 1.f);

	// кэш шрифтов
	class UFont* FontBig = nullptr;
	class UFont* FontSmall = nullptr;
};
