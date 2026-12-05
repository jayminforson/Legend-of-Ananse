// Legend of Ananse

#include "AnanseGameplayTags.h"

namespace AnanseGameplayTags
{
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Composure_Broken, "State.Composure.Broken", "Composure is at 0: the target is open to a Twist.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Pinned, "State.Pinned", "Pinned by the staff: briefly stunned and unable to move.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Invulnerable, "State.Invulnerable", "Can't be hit.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Slip_Perfect, "State.Slip.Perfect", "Opening of a slip: an attack landing now is a perfect slip.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Threaded, "State.Threaded", "Tied by silk after a perfect slip: next Silk Pull on it is free.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Slip, "Cooldown.Slip", "Slip is cooling down.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Staggered, "State.Staggered", "Knocked off balance: can't move or attack.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Held, "State.Held", "Held by Ananse as a Twist shield.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Bound, "State.Bound", "Tied by a silk bind: can't move or attack.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Bind, "Cooldown.Bind", "Silk bind recovering.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Melee, "Cooldown.Melee", "Light attack recovering.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(Cooldown_Twist, "Cooldown.Twist", "Twist recovering.");
	UE_DEFINE_GAMEPLAY_TAG_COMMENT(State_Dead, "State.Dead", "Defeated: Health 0 or fell into a hazard.");
}
