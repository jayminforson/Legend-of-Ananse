// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AttributeSet.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.generated.h"

/**
 *  Core combat attributes shared by Ananse and enemies.
 *  Health is physical damage taken; Composure is an enemy's poise against Ananse's trickery.
 *  When Composure reaches 0 the owner is open to a Twist.
 */
UCLASS()
class ANANSE_API UAnanseAttributeSet : public UAttributeSet
{
	GENERATED_BODY()

public:

	UAnanseAttributeSet();

	UPROPERTY(BlueprintReadOnly, Category="Attributes|Health", ReplicatedUsing=OnRep_Health)
	FGameplayAttributeData Health;
	ATTRIBUTE_ACCESSORS_BASIC(UAnanseAttributeSet, Health)

	UPROPERTY(BlueprintReadOnly, Category="Attributes|Health", ReplicatedUsing=OnRep_MaxHealth)
	FGameplayAttributeData MaxHealth;
	ATTRIBUTE_ACCESSORS_BASIC(UAnanseAttributeSet, MaxHealth)

	UPROPERTY(BlueprintReadOnly, Category="Attributes|Composure", ReplicatedUsing=OnRep_Composure)
	FGameplayAttributeData Composure;
	ATTRIBUTE_ACCESSORS_BASIC(UAnanseAttributeSet, Composure)

	UPROPERTY(BlueprintReadOnly, Category="Attributes|Composure", ReplicatedUsing=OnRep_MaxComposure)
	FGameplayAttributeData MaxComposure;
	ATTRIBUTE_ACCESSORS_BASIC(UAnanseAttributeSet, MaxComposure)

	/** Odomankoma's Wake: filled by Twists (Ananse only, for now just the meter) */
	UPROPERTY(BlueprintReadOnly, Category="Attributes|Wake", ReplicatedUsing=OnRep_Wake)
	FGameplayAttributeData Wake;
	ATTRIBUTE_ACCESSORS_BASIC(UAnanseAttributeSet, Wake)

	UPROPERTY(BlueprintReadOnly, Category="Attributes|Wake", ReplicatedUsing=OnRep_MaxWake)
	FGameplayAttributeData MaxWake;
	ATTRIBUTE_ACCESSORS_BASIC(UAnanseAttributeSet, MaxWake)

	virtual void GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const override;

	/** Clamps current values before any change is applied */
	virtual void PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue) override;

	/** Clamps base values after instant gameplay effects */
	virtual void PostGameplayEffectExecute(const struct FGameplayEffectModCallbackData& Data) override;

	/** Keeps the current value inside the new maximum when a max attribute changes */
	virtual void PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue) override;

protected:

	UFUNCTION()
	void OnRep_Health(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxHealth(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Composure(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxComposure(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_Wake(const FGameplayAttributeData& OldValue);

	UFUNCTION()
	void OnRep_MaxWake(const FGameplayAttributeData& OldValue);
};
