// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AnanseGA_Twist.generated.h"

class AAnanseEnemyBase;
class AAnanseCharacter;

UENUM(BlueprintType)
enum class EAnanseTwistOutcome : uint8
{
	None,
	/** Bound and flung into another enemy */
	Fling,
	/** Thrown into a hazard (pit, ledge, explosive) */
	Hazard,
	/** Tied to Ananse's front as a shield */
	Shield
};

/**
 *  Twist: the finisher on an enemy whose Composure is broken (State.Composure.Broken),
 *  within reach. The outcome is chosen from the surroundings:
 *    another enemy near it -> Fling into that enemy;
 *    a hazard near it      -> throw it into the Hazard;
 *    otherwise             -> hold it as a Shield.
 *  Every Twist fills Odomankoma's Wake. Distances and amounts come from UAnanseComposureTuning.
 */
UCLASS()
class ANANSE_API UAnanseGA_Twist : public UGameplayAbility
{
	GENERATED_BODY()

public:

	UAnanseGA_Twist();

	UPROPERTY(EditDefaultsOnly, Category="Twist", meta=(Units="s"))
	float CooldownTime = 1.f;

	/** How many Twists ended in each outcome this run (tests) */
	static int32 GetOutcomeCount(EAnanseTwistOutcome Outcome);

	/** The broken enemy a Twist would take now, if any */
	static AAnanseEnemyBase* FindTwistTarget(const AAnanseCharacter* Ananse);

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

private:

	mutable FGameplayTagContainer CooldownTagContainer;
};
