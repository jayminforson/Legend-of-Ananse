// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "Components/Button.h"
#include "AnansePauseMenuWidget.generated.h"

class UTextBlock;
class UVerticalBox;

/** A menu button that reports its own row number when pressed */
UCLASS()
class ANANSE_API UAnanseMenuButton : public UButton
{
	GENERATED_BODY()

public:

	UAnanseMenuButton();

	int32 Row = INDEX_NONE;
	TFunction<void(int32)> OnRowClicked;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> Text;

private:

	UFUNCTION()
	void HandleClicked();
};

UENUM()
enum class EAnanseMenuPage : uint8
{
	Main,
	Pause,
	Settings,
	Controls,
	Glossary,
	Credits
};

/**
 *  Every menu of the game, built in C++ (no widget assets) and usable with the PS4 pad alone:
 *  D-pad / left stick move between rows, Cross presses, D-pad left / right change a setting,
 *  Circle goes back. Mouse and keyboard work too.
 *    Main     - Continue (Ananse Ntontan, the saved web), New Game, Settings, Quit
 *    Pause    - Resume, Restart from shrine, Settings, Main menu, Quit
 *    Settings - difficulty, graphics quality, resolution scale, camera speed, invert Y, subtitles,
 *               camera shake, colour-blind-safe markers, hold to repeat, VSync, name labels
 *    Controls - the PS4 button legend, and remapping for pad and keyboard
 *    Glossary - the Twi words of the tale
 *  Settings save as soon as they change (AnanseSettings).
 */
UCLASS()
class ANANSE_API UAnansePauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Show a page and focus its first row */
	void ShowPage(EAnanseMenuPage Page);

	EAnanseMenuPage GetPage() const { return Page; }

	/** True for the start-of-game menu (no Resume, Circle doesn't close it) */
	bool bMainMenu = false;

	/** Started at launch over the fresh Prologue: New Game just starts playing */
	bool bFreshStart = false;

	/** Refresh labels (kept for callers) */
	void Refresh() { RefreshLabels(); }

	/** Give keyboard / gamepad focus to the first row */
	void FocusFirstButton(APlayerController* PC);

	/** Row labels on the current page (tests and the bot read them) */
	TArray<FString> GetRowLabels() const;

	/** The row that has focus, or INDEX_NONE */
	int32 GetFocusedRow() const;

	bool IsCapturingKey() const { return CaptureRow != INDEX_NONE; }

protected:

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual FReply NativeOnPreviewKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;
	virtual void NativeTick(const FGeometry& MyGeometry, float InDeltaTime) override;

private:

	struct FRow
	{
		TFunction<FText()> Label;
		TFunction<void(int32 Dir)> Change; // Dir: +1 press / right, -1 left
		bool bOption = false;               // left / right change it
	};

	void Build();
	void AddRow(TFunction<FText()> Label, TFunction<void(int32)> Change, bool bOption = false);
	void AddHeading(const FText& Text, int32 Size, const FLinearColor& Color, bool bCentre = true);
	void AddImage(const TCHAR* Texture, const FVector2D& Size);
	void AddFooter();
	void StyleRows();
	/** A row shown but not selectable (Continue with no save) */
	void AddDisabledRow(const FText& Label);
	void RefreshLabels();
	void Back();

	// Actions
	void Resume();
	void Continue();
	void NewGame();
	void RestartFromShrine();
	void ToMainMenu();
	void Quit();

	EAnanseMenuPage Page = EAnanseMenuPage::Pause;
	TArray<FRow> Rows;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UAnanseMenuButton>> Buttons;

	UPROPERTY(Transient)
	TObjectPtr<UVerticalBox> Box;

	UPROPERTY(Transient)
	TObjectPtr<class UImage> Backdrop;

	UPROPERTY(Transient)
	TObjectPtr<class UImage> Portrait;

	UPROPERTY(Transient)
	TObjectPtr<class USizeBox> PanelSize;

	UPROPERTY(Transient)
	TObjectPtr<class UBorder> PanelBorder;

	UPROPERTY(Transient)
	TObjectPtr<class USizeBox> PortraitBox;

	int32 StyledFocus = -2;
	int32 PendingFocus = 0;

	/** Controls page: row being remapped, and whether it waits for a pad button (else a key) */
	int32 CaptureRow = INDEX_NONE;
	bool bCapturePad = true;
};
