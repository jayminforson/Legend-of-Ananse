// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Blueprint/UserWidget.h"
#include "AnanseHUDWidget.generated.h"

class AAnanseCharacter;

/**
 *  Ananse's HUD, drawn entirely from C++ (no widget assets):
 *  Health and Odomankoma's Wake bars, slip cooldown and staff state, a marker on the
 *  lock-on target with its Composure bar, and a Twist prompt when a broken enemy is in reach.
 *  Debug: Ananse.ShowComposure draws Composure over every enemy.
 */
UCLASS()
class ANANSE_API UAnanseHUDWidget : public UUserWidget
{
	GENERATED_BODY()

public:

	/** When the HUD last showed a TWIST prompt (real time; tests) */
	static double GLastTwistPromptTime;


	/** Show Composure bars over all enemies (Ananse.ShowComposure) */
	static bool bShowAllComposure;

	/** Text the HUD shows for the Twist prompt, for tests ("" when hidden) */
	FString GetTwistPromptText() const;

protected:

	virtual int32 NativePaint(const FPaintArgs& Args, const FGeometry& AllottedGeometry, const FSlateRect& MyCullingRect,
		FSlateWindowElementList& OutDrawElements, int32 LayerId, const FWidgetStyle& InWidgetStyle, bool bParentEnabled) const override;

private:

	AAnanseCharacter* GetAnanse() const;
};
