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

	/** Can't be hit (e.g. during a slip). */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Invulnerable);

	/** The opening of a slip: an attack landing now is a perfect slip. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Slip_Perfect);

	/** Tied by a silk thread after a perfect slip: the next Silk Pull on it is free. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Threaded);

	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Slip);

	/** Knocked off balance (e.g. hit by a flung enemy): can't move or attack. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Staggered);

	/** Held by Ananse as a Twist shield. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Held);

	/** Tied by a silk bind: can't move or attack. */
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(State_Bound);

	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Bind);

	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Melee);
	ANANSE_API UE_DECLARE_GAMEPLAY_TAG_EXTERN(Cooldown_Twist);
}
