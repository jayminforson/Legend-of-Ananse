// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AnanseGA_LightAttack.generated.h"

/**
 *  Baseline light staff attack: a 3-hit combo (the third hit is heavier).
 *  Plain hits: small Health damage and a tiny Composure drain, from UAnanseComposureTuning.
 *  Needs the staff in hand. Pressing again within ComboWindow continues the combo.
 */
UCLASS()
class ANANSE_API UAnanseGA_LightAttack : public UGameplayAbility
{
	GENERATED_BODY()

public:

	UAnanseGA_LightAttack();

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(Units="cm"))
	float Reach = 170.f;

	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(Units="cm"))
	float SweepRadius = 70.f;

	/** Time after a hit in which the next press continues the combo */
	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(Units="s"))
	float ComboWindow = 0.8f;

	/** Minimum time between swings */
	UPROPERTY(EditDefaultsOnly, Category="Melee", meta=(Units="s"))
	float SwingCooldown = 0.25f;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

private:

	mutable FGameplayTagContainer CooldownTagContainer;
};
