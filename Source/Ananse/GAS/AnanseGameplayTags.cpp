// Legend of Ananse

#include "AnanseGameplayTags.h"

namespace AnanseGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Composure_Broken, "State.Composure.Broken", "Composure is at 0: the target is open to a Twist.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Pinned, "State.Pinned", "Pinned by the staff: briefly stunned and unable to move.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Defeated: Health 0 or fell into a hazard.");
}
