// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AnansePauseMenuWidget.generated.h"

class UButton;
class UTextBlock;

/**
 *  Pause menu built in C++ (no widget assets): Resume, Restart from checkpoint,
 *  VSync on/off (the 60 fps cap) and Quit.
 */
UCLASS()
class ANANSE_API UAnansePauseMenuWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** Refresh labels (e.g. VSync state) when the menu opens */
	void Refresh();

	/** Current VSync state from the game's settings */
	static bool IsVSyncOn();

	/** Turn VSync on or off and save it */
	static void SetVSync(bool bEnabled);

	/** Give keyboard / gamepad focus to the first button */
	void FocusFirstButton(APlayerController* PC);

protected:

	virtual void NativeOnInitialized() override;
	virtual FReply NativeOnKeyDown(const FGeometry& InGeometry, const FKeyEvent& InKeyEvent) override;

	UFUNCTION()
	void HandleLabels();

	UFUNCTION()
	void HandleResume();

	UFUNCTION()
	void HandleRestart();

	UFUNCTION()
	void HandleVSync();

	UFUNCTION()
	void HandleQuit();

private:

	UButton* MakeButton(class UVerticalBox* Box, const FText& Label, UTextBlock*& OutText);

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> VSyncText;

	UPROPERTY(Transient)
	TObjectPtr<UTextBlock> LabelsText;

	UPROPERTY(Transient)
	TObjectPtr<UButton> FirstButton;
};
