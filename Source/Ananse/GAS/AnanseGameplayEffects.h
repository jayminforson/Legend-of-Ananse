// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameplayEffect.h"
#include "AnanseGameplayEffects.generated.h"

class UAbilitySystemComponent;

namespace AnanseSetByCaller
{
	/** SetByCaller key for UAnanseGE_ComposureDamage: amount of Composure to remove (positive number) */
	ANANSE_API extern const FName ComposureDamage;
}

/** Instant: removes SetByCaller(ComposureDamage) Composure from the target */
UCLASS()
class ANANSE_API UAnanseGE_ComposureDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UAnanseGE_ComposureDamage();
};

/** Short stun from being pinned by the staff. The spec grants State.Pinned for its duration */
UCLASS()
class ANANSE_API UAnanseGE_Pinned : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UAnanseGE_Pinned();
};

/** Helpers so gameplay code can apply Ananse's core effects in one call */
namespace AnanseEffects
{
	/** Remove Composure from Target. Returns true if applied */
	ANANSE_API bool ApplyComposureDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount);

	/** Pin Target for Duration seconds (grants State.Pinned). Returns true if applied */
	ANANSE_API bool ApplyPinned(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Duration);
}
