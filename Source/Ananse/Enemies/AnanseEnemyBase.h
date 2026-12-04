// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayEffectTypes.h"
#include "AnanseLockOnTarget.h"
#include "AnanseEnemyBase.generated.h"

class UAbilitySystemComponent;
class UAnanseAttributeSet;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnanseComposureBrokenChanged, AAnanseEnemyBase*, Enemy, bool, bBroken);

/**
 *  Base class for enemies Ananse can outwit.
 *  Owns its own Ability System Component and attribute set. When Composure falls to 0
 *  the enemy gains State.Composure.Broken, marking it open to a Twist; the tag is removed
 *  once Composure recovers above 0.
 */
UCLASS(abstract)
class ANANSE_API AAnanseEnemyBase : public ACharacter, public IAbilitySystemInterface, public IAnanseLockOnTarget
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UAnanseAttributeSet> AttributeSet;

public:

	AAnanseEnemyBase();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category="Abilities")
	UAnanseAttributeSet* GetAttributeSet() const { return AttributeSet; }

	/** Defeat this enemy: Health to 0, State.Dead, out of lock-on, collision off, hidden shortly after */
	UFUNCTION(BlueprintCallable, Category="Abilities")
	virtual void Defeat();

	UFUNCTION(BlueprintPure, Category="Abilities")
	bool IsDefeated() const { return bDefeated; }

	UPROPERTY(BlueprintAssignable, Category="Abilities")
	FAnanseComposureBrokenChanged OnDefeated;

	/** True while Composure is broken and the enemy is open to a Twist */
	UFUNCTION(BlueprintPure, Category="Abilities")
	bool IsOpenToTwist() const;

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override;

	/** Height above the actor origin the lock-on aims at (roughly chest height) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On", meta=(Units="cm"))
	float LockOnHeightOffset = 40.f;

	/** Fires when the enemy becomes open to a Twist, or recovers */
	UPROPERTY(BlueprintAssignable, Category="Abilities")
	FAnanseComposureBrokenChanged OnComposureBrokenChanged;

protected:

	virtual void BeginPlay() override;

	virtual void PossessedBy(AController* NewController) override;

	/** Called when State.Pinned is added or removed. Base version stops movement while pinned */
	virtual void OnPinnedChanged(bool bPinned);

	/** Blueprint hook for pinned reactions */
	UFUNCTION(BlueprintImplementableEvent, Category="Abilities", meta=(DisplayName="On Pinned Changed"))
	void BP_OnPinnedChanged(bool bPinned);

	/** Blueprint hook for reactions (stagger animation, VFX) when Composure breaks or recovers */
	UFUNCTION(BlueprintImplementableEvent, Category="Abilities", meta=(DisplayName="On Composure Broken Changed"))
	void BP_OnComposureBrokenChanged(bool bBroken);

private:

	void InitAbilitySystem();

	void HandleComposureChanged(const FOnAttributeChangeData& Data);

	void HandlePinnedTagChanged(const FGameplayTag Tag, int32 NewCount);

	bool bAbilitySystemInitialized = false;

	bool bDefeated = false;

	void HandleHealthChanged(const FOnAttributeChangeData& Data);
};
