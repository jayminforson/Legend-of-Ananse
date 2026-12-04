// Legend of Ananse

#include "AnanseAttributeSet.h"
#include "GameplayEffectExtension.h"
#include "Net/UnrealNetwork.h"

UAnanseAttributeSet::UAnanseAttributeSet()
{
	InitMaxHealth(100.f);
	InitHealth(100.f);
	InitMaxComposure(100.f);
	InitComposure(100.f);
	InitMaxWake(100.f);
	InitWake(0.f);
}

void UAnanseAttributeSet::GetLifetimeReplicatedProps(TArray<FLifetimeProperty>& OutLifetimeProps) const
{
	Super::GetLifetimeReplicatedProps(OutLifetimeProps);

	DOREPLIFETIME_CONDITION_NOTIFY(UAnanseAttributeSet, Health, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UAnanseAttributeSet, MaxHealth, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UAnanseAttributeSet, Composure, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UAnanseAttributeSet, MaxComposure, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UAnanseAttributeSet, Wake, COND_None, REPNOTIFY_Always);
	DOREPLIFETIME_CONDITION_NOTIFY(UAnanseAttributeSet, MaxWake, COND_None, REPNOTIFY_Always);
}

void UAnanseAttributeSet::PreAttributeChange(const FGameplayAttribute& Attribute, float& NewValue)
{
	Super::PreAttributeChange(Attribute, NewValue);

	if (Attribute == GetHealthAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxHealth());
	}
	else if (Attribute == GetComposureAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxComposure());
	}
	else if (Attribute == GetWakeAttribute())
	{
		NewValue = FMath::Clamp(NewValue, 0.f, GetMaxWake());
	}
	else if (Attribute == GetMaxHealthAttribute() || Attribute == GetMaxComposureAttribute() || Attribute == GetMaxWakeAttribute())
	{
		NewValue = FMath::Max(NewValue, 1.f);
	}
}

void UAnanseAttributeSet::PostGameplayEffectExecute(const FGameplayEffectModCallbackData& Data)
{
	Super::PostGameplayEffectExecute(Data);

	if (Data.EvaluatedData.Attribute == GetHealthAttribute())
	{
		SetHealth(FMath::Clamp(GetHealth(), 0.f, GetMaxHealth()));
	}
	else if (Data.EvaluatedData.Attribute == GetComposureAttribute())
	{
		SetComposure(FMath::Clamp(GetComposure(), 0.f, GetMaxComposure()));
	}
	else if (Data.EvaluatedData.Attribute == GetWakeAttribute())
	{
		SetWake(FMath::Clamp(GetWake(), 0.f, GetMaxWake()));
	}
}

void UAnanseAttributeSet::PostAttributeChange(const FGameplayAttribute& Attribute, float OldValue, float NewValue)
{
	Super::PostAttributeChange(Attribute, OldValue, NewValue);

	if (Attribute == GetMaxHealthAttribute() && GetHealth() > NewValue)
	{
		if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
		{
			ASC->ApplyModToAttribute(GetHealthAttribute(), EGameplayModOp::Override, NewValue);
		}
	}
	else if (Attribute == GetMaxComposureAttribute() && GetComposure() > NewValue)
	{
		if (UAbilitySystemComponent* ASC = GetOwningAbilitySystemComponent())
		{
			ASC->ApplyModToAttribute(GetComposureAttribute(), EGameplayModOp::Override, NewValue);
		}
	}
}

void UAnanseAttributeSet::OnRep_Health(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UAnanseAttributeSet, Health, OldValue);
}

void UAnanseAttributeSet::OnRep_MaxHealth(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UAnanseAttributeSet, MaxHealth, OldValue);
}

void UAnanseAttributeSet::OnRep_Composure(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UAnanseAttributeSet, Composure, OldValue);
}

void UAnanseAttributeSet::OnRep_MaxComposure(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UAnanseAttributeSet, MaxComposure, OldValue);
}

void UAnanseAttributeSet::OnRep_Wake(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UAnanseAttributeSet, Wake, OldValue);
}

void UAnanseAttributeSet::OnRep_MaxWake(const FGameplayAttributeData& OldValue)
{
	GAMEPLAYATTRIBUTE_REPNOTIFY(UAnanseAttributeSet, MaxWake, OldValue);
}
