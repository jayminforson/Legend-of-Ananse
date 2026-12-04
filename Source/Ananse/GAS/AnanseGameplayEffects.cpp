// Legend of Ananse

#include "AnanseGameplayEffects.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameplayTags.h"

const FName AnanseSetByCaller::ComposureDamage(TEXT("Ananse.ComposureDamage"));
const FName AnanseSetByCaller::HealthDamage(TEXT("Ananse.HealthDamage"));
const FName AnanseSetByCaller::WakeGain(TEXT("Ananse.WakeGain"));

UAnanseGE_WakeGain::UAnanseGE_WakeGain()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = AnanseSetByCaller::WakeGain;

	FGameplayModifierInfo Mod;
	Mod.Attribute = UAnanseAttributeSet::GetWakeAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	Modifiers.Add(Mod);
}

UAnanseGE_HealthDamage::UAnanseGE_HealthDamage()
{
	DurationPolicy = EGameplayEffectDurationType::Instant;

	FSetByCallerFloat SetByCaller;
	SetByCaller.DataName = AnanseSetByCaller::HealthDamage;

	FGameplayModifierInfo Mod;
	Mod.Attribute = UAnanseAttributeSet::GetHealthAttribute();
	Mod.ModifierOp = EGameplayModOp::Additive;
	Mod.ModifierMagnitude = FGameplayEffectModifierMagnitude(SetByCaller);
	Modifiers.Add(Mod);
}

UAnanseGE_TimedTag::UAnanseGE_TimedTag()
{
	DurationPolicy = EGameplayEffectDurationType::HasDuration;
	DurationMagnitude = FGameplayEffectModifierMagnitude(FScalableFloat(1.f));
}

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

	bool ApplyHealthDamage(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, float Amount)
	{
		if (!Target || Amount <= 0.f)
		{
			return false;
		}
		UAbilitySystemComponent* Instigator = Source ? Source : Target;
		FGameplayEffectSpecHandle Spec = Instigator->MakeOutgoingSpec(UAnanseGE_HealthDamage::StaticClass(), 1.f, Instigator->MakeEffectContext());
		if (!Spec.IsValid())
		{
			return false;
		}
		Spec.Data->SetSetByCallerMagnitude(AnanseSetByCaller::HealthDamage, -Amount);
		return Instigator->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target).WasSuccessfullyApplied();
	}

	bool ApplyTimedTag(UAbilitySystemComponent* Source, UAbilitySystemComponent* Target, const FGameplayTag& Tag, float Duration)
	{
		if (!Target || !Tag.IsValid() || Duration <= 0.f)
		{
			return false;
		}
		UAbilitySystemComponent* Instigator = Source ? Source : Target;
		FGameplayEffectSpecHandle Spec = Instigator->MakeOutgoingSpec(UAnanseGE_TimedTag::StaticClass(), 1.f, Instigator->MakeEffectContext());
		if (!Spec.IsValid())
		{
			return false;
		}
		Spec.Data->SetDuration(Duration, true);
		Spec.Data->DynamicGrantedTags.AddTag(Tag);
		return Instigator->ApplyGameplayEffectSpecToTarget(*Spec.Data, Target).WasSuccessfullyApplied();
	}

	bool ApplyWakeGain(UAbilitySystemComponent* Target, float Amount)
	{
		if (!Target || Amount <= 0.f)
		{
			return false;
		}
		FGameplayEffectSpecHandle Spec = Target->MakeOutgoingSpec(UAnanseGE_WakeGain::StaticClass(), 1.f, Target->MakeEffectContext());
		if (!Spec.IsValid())
		{
			return false;
		}
		Spec.Data->SetSetByCallerMagnitude(AnanseSetByCaller::WakeGain, Amount);
		return Target->ApplyGameplayEffectSpecToSelf(*Spec.Data).WasSuccessfullyApplied();
	}

	int32 RemoveTimedTag(UAbilitySystemComponent* Target, const FGameplayTag& Tag)
	{
		return Target ? Target->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(Tag)) : 0;
	}
}
