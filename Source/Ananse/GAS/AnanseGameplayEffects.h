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

	/** SetByCaller key for UAnanseGE_HealthDamage: amount of Health to remove (positive number) */
	ANANSE_API extern const FName HealthDamage;

	/** SetByCaller key for UAnanseGE_WakeGain: Odomankoma's Wake to add */
	ANANSE_API extern const FName WakeGain;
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

/** Instant: removes SetByCaller(HealthDamage) Health from the target */
UCLASS()
class ANANSE_API UAnanseGE_HealthDamage : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UAnanseGE_HealthDamage();
};

/** Instant: adds SetByCaller(WakeGain) to Odomankoma's Wake */
UCLASS()
class ANANSE_API UAnanseGE_WakeGain : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UAnanseGE_WakeGain();
};

/** Generic timed effect. The spec sets the duration and grants the tag (used for cooldowns and short states) */
UCLASS()
class ANANSE_API UAnanseGE_TimedTag : public UGameplayEffect
{
	GENERATED_BODY()

public:
	UAnanseGE_TimedTag();
};

/** Helpers so gameplay code can apply Ananse's core effects in one call */
namespace AnanseEffects
{
	/** Remove Composure from Target. Returns true if applied */
	ANANSE_API bool ApplyComposureDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount);

	/** Pin Target for Duration seconds (grants State.Pinned). Returns true if applied */
	ANANSE_API bool ApplyPinned(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Duration);

	/** Remove Health from Target. Returns true if applied */
	ANANSE_API bool ApplyHealthDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount);

	/** Grant Tag on Target for Duration seconds. Returns true if applied */
	ANANSE_API bool ApplyTimedTag(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, const FGameplayTag& Tag, float Duration);

	/** Add Odomankoma's Wake to Target. Returns true if applied */
	ANANSE_API bool ApplyWakeGain(UAbilitySystemComponent* Target, float Amount);

	/** Remove every active effect that grants Tag. Returns how many were removed */
	ANANSE_API int32 RemoveTimedTag(UAbilitySystemComponent* Target, const FGameplayTag& Tag);
}
