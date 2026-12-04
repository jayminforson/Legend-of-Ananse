// Legend of Ananse

#pragma once

#include "NativeGameplayTags.h"

namespace AnanseGameplayTags
{
	/** Enemy Composure has reached 0: the enemy is open to Ananse's Twist. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Composure_Broken);

	/** Pinned by Ananse's staff: briefly stunned and unable to move. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Pinned);

	/** Defeated (Health 0, fell into a hazard). */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Dead);
}
