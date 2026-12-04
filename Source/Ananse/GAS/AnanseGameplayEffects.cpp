// Legend of Ananse

#include "AnanseGameplayEffects.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameplayTags.h"

const FName AnanseSetByCaller::ComposureDamage(TEXT("Ananse.ComposureDamage"));

UAnanseGE_ComposureDamage::UAnanseGE_ComposureDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = AnanseSetByCaller::ComposureDamage;

	FGameplayModifierInfo Mod;
	Mod.Attribute = UAnanseAttributeSet::GetComposureAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	Modifiers.Add(Mod);
}

UAnanseGE_Pinned::UAnanseGE_Pinned()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(1.5f));
}

namespace AnanseEffects
{
	bool ApplyComposureDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount)
	{
		if (!Target || Amount <= 0.f)
		{
			return false;
		}
		UAbilitySystemComponent* Instigator = Source ? Source : Target;
		FGameplayEffectContextHandle Context = Instigator->MakeEffectContext();
		FGameplayEffectSpecHandle Spec = Instigator->MakeOutgoingSpec(UAnanseGE_ComposureDamage::StaticClass(), 1.f, Context);
		if (!Spec.IsValid())
		{
			return false;
		}
		// Modifier is additive, so damage is applied as a negative value
		Spec.Data->SetSetByCallerMagnitude(AnanseSetByCaller::ComposureDamage, -Amount);
		return Instigator->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target).WasSuccessfullyApplied();
	}

	bool ApplyPinned(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Duration)
	{
		if (!Target || Duration <= 0.f)
		{
			return false;
		}
		UAbilitySystemComponent* Instigator = Source ? Source : Target;
		FGameplayEffectContextHandle Context = Instigator->MakeEffectContext();
		FGameplayEffectSpecHandle Spec = Instigator->MakeOutgoingSpec(UAnanseGE_Pinned::StaticClass(), 1.f, Context);
		if (!Spec.IsValid())
		{
			return false;
		}
		Spec.Data->SetDuration(Duration, true);
		Spec.Data->DynamicGrantedTags.AddTag(AnanseGameplayTags::State_Pinned);
		return Instigator->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target).WasSuccessfullyApplied();
	}
}
