// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "AnansePlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;
class UInputAction;
class UAnansePauseMenuWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS()
class ANANSE_API AAnansePlayerController : public APlayerController
{
	GENERATED_BODY()
	
protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category ="Input|Input Mappings")
	TArray<UInputMappingContext*> DefaultMappingContexts;

	/** HUD widget created for the local player (C++ HUD by default) */
	UPROPERTY(EditAnywhere, Category="UI")
	TSubclassOf<UUserWidget> HUDWidgetClass;

	UPROPERTY(Transient)
	TObjectPtr<UUserWidget> HUDWidget;

public:

	/** The HUD widget on screen (nullptr before BeginPlay or for remote players) */
	UUserWidget* GetHUDWidget() const { return HUDWidget; }

	/** Open or close the pause menu (pauses the game) */
	UFUNCTION(BlueprintCallable, Category="UI")
	void SetPauseMenuOpen(bool bOpen);

	UFUNCTION(BlueprintPure, Category="UI")
	bool IsPauseMenuOpen() const;

	/** The start-of-game menu (Continue, New Game, Settings, Quit) */
	void OpenMainMenu(bool bFreshStart);

	/** The open menu, if any (tests and the bot read it) */
	UAnansePauseMenuWidget* GetMenu() const;

	/** Has the start-of-game menu been shown in this run of the game */
	static bool bMainMenuShownThisRun;

	/** Show a story text card (centre screen) for Duration seconds. 0 = until replaced */
	UFUNCTION(BlueprintCallable, Category="UI")
	void ShowTextCard(const FText& Title, const FText& Body, float Duration);

	/** Story cards shown this session, oldest first (the pause menu's Journal) */
	static const TArray<TPair<FText, FText>>& GetJournal();

	/** Show a tutorial prompt (lower screen) for Duration seconds */
	UFUNCTION(BlueprintCallable, Category="UI")
	void ShowPrompt(const FText& Text, float Duration);

	/** A spoken line, shown as a subtitle with the speaker's name when subtitles are on */
	UFUNCTION(BlueprintCallable, Category="UI")
	void ShowSubtitle(const FText& Speaker, const FText& Line, float Duration);
	FText GetSubtitleSpeaker() const { return SubtitleSpeaker; }
	FText GetSubtitleLine() const { return SubtitleLine; }

	/** Big area name across the screen for a few seconds ("The Village") */
	UFUNCTION(BlueprintCallable, Category="UI")
	void ShowAreaBanner(const FText& AreaName);
	FText GetAreaBanner() const { return AreaBanner; }
	float GetAreaBannerAlpha() const;

	/** The current objective, always shown at the top of the screen */
	UFUNCTION(BlueprintCallable, Category="UI")
	void SetObjective(const FText& Objective) { ObjectiveText = Objective; }
	FText GetObjective() const { return ObjectiveText; }

	/** What the HUD should draw right now (empty when nothing is showing) */
	FText GetCardTitle() const { return CardTitle; }
	FText GetCardBody() const { return CardBody; }
	FText GetPromptText() const { return PromptText; }

	virtual void Tick(float DeltaSeconds) override;

private:

	void TogglePauseMenu();

	UPROPERTY(Transient)
	TObjectPtr<UAnansePauseMenuWidget> PauseMenu;

	UPROPERTY(Transient)
	TObjectPtr<UInputAction> PauseAction;

	UPROPERTY(Transient)
	TObjectPtr<UInputMappingContext> MenuMappingContext;

	FText CardTitle;
	FText CardBody;
	float CardTimeLeft = 0.f;
	FText PromptText;
	FText ObjectiveText;
	FText AreaBanner;
	double AreaBannerTime = -100.0;
	float PromptTimeLeft = 0.f;
	FText SubtitleSpeaker;
	FText SubtitleLine;
	float SubtitleTimeLeft = 0.f;

protected:

	/** Input Mapping Contexts */
	UPROPERTY(EditAnywhere, Category="Input|Input Mappings")
	TArray<UInputMappingContext*> MobileExcludedMappingContexts;

	/** Mobile controls widget to spawn */
	UPROPERTY(EditAnywhere, Category="Input|Touch Controls")
	TSubclassOf<UUserWidget> MobileControlsWidgetClass;

	/** Pointer to the mobile controls widget */
	UPROPERTY()
	TObjectPtr<UUserWidget> MobileControlsWidget;

	/** If true, the player will use UMG touch controls even if not playing on mobile platforms */
	UPROPERTY(EditAnywhere, Config, Category = "Input|Touch Controls")
	bool bForceTouchControls = false;

	/** Gameplay initialization */
	virtual void BeginPlay() override;

public:
	/** Development builds: log raw key events (Ananse.LogKeys 1) and remember the last device used */
	virtual bool InputKey(const FInputKeyEventArgs& Params) override;

	/** On-screen controls hint (toggle: H / Share). Shown at start */
	void ToggleControlsHint() { bShowControlsHint = !bShowControlsHint; }
	bool IsControlsHintShown() const { return bShowControlsHint; }

	/** True when the last button or stick input came from a gamepad (for HUD prompts) */
	UFUNCTION(BlueprintPure, Category="Input")
	bool WasLastInputGamepad() const { return bLastInputGamepad; }

protected:
	bool bLastInputGamepad = false;
	bool bShowControlsHint = true;

	/** Input mapping context setup */
	virtual void SetupInputComponent() override;

	/** Returns true if the player should use UMG touch controls */
	bool ShouldUseTouchControls() const;

};
