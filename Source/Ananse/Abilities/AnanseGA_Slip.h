// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Abilities/GameplayAbility.h"
#include "AnanseGA_Slip.generated.h"

/**
 *  Slip: Ananse's only defence (no shield, no block).
 *  A short dodge in the input direction (a back-step with no input). Grants State.Invulnerable
 *  for InvulnerableTime and State.Slip.Perfect for PerfectWindow from the start; an enemy attack
 *  that would have landed during the perfect window is a perfect slip (see AnanseCombat).
 *  No stamina; short cooldown.
 */
UCLASS()
class ANANSE_API UAnanseGA_Slip : public UGameplayAbility
{
	GENERATED_BODY()

public:

	UAnanseGA_Slip();

	UPROPERTY(EditDefaultsOnly, Category="Slip", meta=(ClampMin="0", Units="cm"))
	float SlipDistance = 450.f;

	UPROPERTY(EditDefaultsOnly, Category="Slip", meta=(ClampMin="0.05", Units="s"))
	float SlipDuration = 0.3f;

	UPROPERTY(EditDefaultsOnly, Category="Slip", meta=(ClampMin="0", Units="s"))
	float InvulnerableTime = 0.35f;

	UPROPERTY(EditDefaultsOnly, Category="Slip", meta=(ClampMin="0", Units="s"))
	float PerfectWindow = 0.15f;

	UPROPERTY(EditDefaultsOnly, Category="Slip", meta=(ClampMin="0", Units="s"))
	float CooldownTime = 0.6f;

	virtual bool CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const override;
	virtual void ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData) override;
	virtual const FGameplayTagContainer* GetCooldownTags() const override;
	virtual void ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const override;

protected:

	UFUNCTION()
	void HandleSlipFinished();

private:

	mutable FGameplayTagContainer CooldownTagContainer;
};
