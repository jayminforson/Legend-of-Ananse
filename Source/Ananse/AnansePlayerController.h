// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/PlayerController.h"
#include "AnansePlayerController.generated.h"

class UInputMappingContext;
class UUserWidget;

/**
 *  Basic PlayerController class for a third person game
 *  Manages input mappings
 */
UCLASS()
class AAnansePlayerController : public APlayerController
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
