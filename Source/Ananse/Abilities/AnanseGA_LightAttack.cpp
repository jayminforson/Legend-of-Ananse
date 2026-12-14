// Legend of Ananse

#include "AnanseGA_LightAttack.h"
#include "AnanseCharacter.h"
#include "AnanseComposureTuning.h"
#include "AnanseEnemyBase.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnComponent.h"
#include "AnanseStaffComponent.h"
#include "Ananse.h"
#include "AnanseFeedback.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"

UAnanseGA_LightAttack::UAnanseGA_LightAttack()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

const FGameplayTagContainer* UAnanseGA_LightAttack::GetCooldownTags() const
{
	if (CooldownTagContainer.IsEmpty())
	{
		CooldownTagContainer.AddTag(AnanseGameplayTags::Cooldown_Melee);
	}
	return &CooldownTagContainer;
}

void UAnanseGA_LightAttack::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		AnanseEffects::ApplyTimedTag(ASC, ASC, AnanseGameplayTags::Cooldown_Melee, SwingCooldown);
	}
}

bool UAnanseGA_LightAttack::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const AAnanseCharacter* Ananse = ActorInfo ? Cast<AAnanseCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	return Ananse && Ananse->GetStaffComponent() && Ananse->GetStaffComponent()->HasStaffInHand();
}

void UAnanseGA_LightAttack::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(ActorInfo->AvatarActor.Get());
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	UWorld* World = Ananse ? Ananse->GetWorld() : nullptr;
	if (!Ananse || !ASC || !World)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Combo step: continue if within the window, else start over
	const double Now = World->GetTimeSeconds();
	Ananse->MeleeComboIndex = (Now - Ananse->LastMeleeTime <= ComboWindow) ? (Ananse->MeleeComboIndex + 1) % 3 : 0;
	Ananse->LastMeleeTime = Now;
	const int32 Step = Ananse->MeleeComboIndex;

	// Face the locked target
	if (const UAnanseLockOnComponent* LockOn = Ananse->GetLockOnComponent())
	{
		if (const AActor* Target = LockOn->GetLockedTarget())
		{
			FVector To = Target->GetActorLocation() - Ananse->GetActorLocation();
			To.Z = 0.f;
			if (!To.IsNearlyZero())
			{
				Ananse->SetActorRotation(To.Rotation());
			}
		}
	}

	Ananse->PlayStaffSwing(Step);
	AnanseFeedback::PlaySfx(Ananse, AnanseFeedback::ESfx::Swing, Step == 2 ? 1.f : 0.7f);

	const FVector Forward = Ananse->GetActorForwardVector();
	const FVector Start = Ananse->GetActorLocation() + Forward * 40.f;
	const FVector End = Ananse->GetActorLocation() + Forward * Reach;

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseLightAttack), false, Ananse);
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(SweepRadius), Params);

	const UAnanseComposureTuning& Tuning = UAnanseComposureTuning::Get(Ananse);
	TSet<AActor*> Struck;
	for (const FHitResult& Hit : Hits)
	{
		AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Hit.GetActor());
		if (!Enemy || Enemy->IsDefeated() || Struck.Contains(Enemy))
		{
			continue;
		}
		Struck.Add(Enemy);
		++Enemy->LightHitsTaken;
		AnanseEffects::ApplyHealthDamage(ASC, Enemy->GetAbilitySystemComponent(), Tuning.GetMeleeHealth(Step));
		AnanseEffects::ApplyComposureDamage(ASC, Enemy->GetAbilitySystemComponent(), Tuning.GetMeleeComposure(Step));
		Enemy->ReactToHit(Ananse->GetActorLocation(), Step == 2 ? 450.f : 220.f);
	}
	if (Struck.Num() > 0)
	{
		AnanseFeedback::PlaySfx(Ananse, AnanseFeedback::ESfx::Hit);
	}
	Ananse->LastMeleeHits = Struck.Num();

	UE_LOG(LogAnanse, Log, TEXT("Light attack %d/3: hit %d"), Step + 1, Struck.Num());
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
