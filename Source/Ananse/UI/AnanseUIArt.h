// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Styling/SlateBrush.h"
#include "Fonts/SlateFontInfo.h"

class UTexture2D;

/**
 *  The game's UI art: textures made by Tools/art/scripts/build_ui.py and imported to
 *  /Game/Ananse/UI/Textures (art direction: Docs/art-direction). Brushes are made once and kept.
 *  Every getter returns nullptr when the texture is missing, so callers can fall back to plain boxes.
 */
namespace AnanseUIArt
{
	ANANSE_API UTexture2D* Texture(const TCHAR* Name);

	/** A plain image brush */
	ANANSE_API const FSlateBrush* Image(const TCHAR* Name);

	/** A 9-slice brush (Margin is the share of the texture that doesn't stretch) */
	ANANSE_API const FSlateBrush* Box(const TCHAR* Name, float Margin);

	/** Cinzel (SIL OFL): titles and story card titles. Falls back to the engine font if the file is missing */
	ANANSE_API FSlateFontInfo TitleFont(int32 Size);

	/** Alegreya Sans (SIL OFL): menu items, prompts and labels */
	ANANSE_API FSlateFontInfo BodyFont(int32 Size, bool bBold = true);

	/** The Sunsum bar's channel, in the texture's width (0..1): where the fill starts and ends */
	constexpr float SunsumChannelStart = 170.f / 1024.f;
	constexpr float SunsumChannelEnd = 854.f / 1024.f;
	constexpr float SunsumAspect = 1024.f / 360.f;

	// Palette, matched to the textures
	const FLinearColor Gold(1.f, 0.84f, 0.48f);
	const FLinearColor Cream(0.96f, 0.91f, 0.80f);
	const FLinearColor Dim(0.55f, 0.50f, 0.44f);
	const FLinearColor Violet(0.80f, 0.45f, 1.f);
	const FLinearColor Teal(0.55f, 0.88f, 0.82f);
}
