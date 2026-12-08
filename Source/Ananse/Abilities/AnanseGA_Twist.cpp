// Legend of Ananse

#include "AnanseGA_Twist.h"
#include "AnanseCharacter.h"
#include "AnanseComposureTuning.h"
#include "AnanseEnemyBase.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnComponent.h"
#include "AnanseTwistHazard.h"
#include "AnanseExplosivePot.h"
#include "AnanseSilkWhip.h"
#include "Ananse.h"
#include "AnanseFeedback.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"

static int32 GTwistCounts[4] = { 0, 0, 0, 0 };

int32 UAnanseGA_Twist::GetOutcomeCount(EAnanseTwistOutcome Outcome)
{
	return GTwistCounts[FMath::Clamp((int32)Outcome, 0, 3)];
}

UAnanseGA_Twist::UAnanseGA_Twist()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::ServerOnly;
}

const FGameplayTagContainer* UAnanseGA_Twist::GetCooldownTags() const
{
	if (CooldownTagContainer.IsEmpty())
	{
		CooldownTagContainer.AddTag(AnanseGameplayTags::Cooldown_Twist);
	}
	return &CooldownTagContainer;
}

void UAnanseGA_Twist::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		AnanseEffects::ApplyTimedTag(ASC, ASC, AnanseGameplayTags::Cooldown_Twist, CooldownTime);
	}
}

AAnanseEnemyBase* UAnanseGA_Twist::FindTwistTarget(const AAnanseCharacter* Ananse)
{
	if (!Ananse || Ananse->GetTwistShield())
	{
		return nullptr;
	}
	const float Reach = UAnanseComposureTuning::Get(Ananse).TwistReach;

	auto IsCandidate = [Ananse, Reach](const AAnanseEnemyBase* Enemy)
	{
		return Enemy && Enemy->bTwistable && !Enemy->IsDefeated() && !Enemy->IsHeldAsShield() && Enemy->IsOpenToTwist()
			&& FVector::Dist(Enemy->GetActorLocation(), Ananse->GetActorLocation()) <= Reach;
	};

	// Prefer the locked target
	if (const UAnanseLockOnComponent* LockOn = Ananse->GetLockOnComponent())
	{
		AAnanseEnemyBase* Locked = Cast<AAnanseEnemyBase>(LockOn->GetLockedTarget());
		if (IsCandidate(Locked))
		{
			return Locked;
		}
	}

	AAnanseEnemyBase* Best = nullptr;
	float BestDist = TNumericLimits<float>::Max();
	for (TActorIterator<AAnanseEnemyBase> It(Ananse->GetWorld()); It; ++It)
	{
		if (IsCandidate(*It))
		{
			const float Dist = FVector::Dist(It->GetActorLocation(), Ananse->GetActorLocation());
			if (Dist < BestDist)
			{
				BestDist = Dist;
				Best = *It;
			}
		}
	}
	return Best;
}

bool UAnanseGA_Twist::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	return Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags)
		&& ActorInfo && FindTwistTarget(Cast<AAnanseCharacter>(ActorInfo->AvatarActor.Get())) != nullptr;
}

void UAnanseGA_Twist::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(ActorInfo->AvatarActor.Get());
	AAnanseEnemyBase* Broken = FindTwistTarget(Ananse);
	if (!Broken || !CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	const UAnanseComposureTuning& Tuning = UAnanseComposureTuning::Get(Ananse);
	const FVector From = Broken->GetActorLocation();
	UWorld* World = Ananse->GetWorld();

	// (a) another enemy nearby: fling into it
	AAnanseEnemyBase* Other = nullptr;
	float OtherDist = Tuning.TwistContextRange;
	for (TActorIterator<AAnanseEnemyBase> It(World); It; ++It)
	{
		if (*It == Broken || It->IsDefeated() || It->IsHeldAsShield())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), From);
		if (Dist <= OtherDist)
		{
			OtherDist = Dist;
			Other = *It;
		}
	}

	// (b) a hazard nearby: throw it in
	IAnanseTwistHazard* Hazard = nullptr;
	if (!Other)
	{
		float HazardDist = Tuning.TwistContextRange;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			IAnanseTwistHazard* Candidate = Cast<IAnanseTwistHazard>(*It);
			if (Candidate && Candidate->IsTwistHazardActive())
			{
				const float Dist = Candidate->GetTwistHazardDistance(From);
				if (Dist <= HazardDist)
				{
					HazardDist = Dist;
					Hazard = Candidate;
				}
			}
		}
	}

	EAnanseTwistOutcome Outcome;
	const TCHAR* Shout = TEXT("TWIST!");
	if (Other)
	{
		Outcome = EAnanseTwistOutcome::Fling;
		Broken->TwistFlingInto(Other, Ananse);
		Shout = TEXT("FLUNG!");
		AAnanseSilkWhip::Spawn(World, Ananse, Broken, 0.7f);  // the silk whips it across
	}
	else if (Hazard)
	{
		Outcome = EAnanseTwistOutcome::Hazard;
		Broken->TwistThrowTowards(Hazard->GetTwistThrowPoint(From), Ananse);
		Shout = Cast<AAnanseExplosivePot>(Cast<UObject>(Hazard)) ? TEXT("INTO THE FIRE!") : TEXT("OVER THE EDGE!");
		AAnanseSilkWhip::Spawn(World, Ananse, Broken, 0.9f);
	}
	else
	{
		// (c) nothing to use: keep it as a shield
		Outcome = EAnanseTwistOutcome::Shield;
		Broken->TwistHoldAsShield(Ananse, Tuning.TwistShieldTime);
		Shout = TEXT("SHIELD!");
		AAnanseSilkWhip::Spawn(World, Ananse, Broken, Tuning.TwistShieldTime);  // tied to Ananse while it lasts
	}
	GTwistCounts[(int32)Outcome]++;

	if (UAnanseLockOnComponent* LockOn = Ananse->GetLockOnComponent())
	{
		if (LockOn->GetLockedTarget() == Broken)
		{
			LockOn->ClearLockOn();
		}
	}

	AnanseEffects::ApplyWakeGain(ActorInfo->AbilitySystemComponent.Get(), Tuning.TwistWakeGain);
	AnanseFeedback::PlaySfx(Ananse, AnanseFeedback::ESfx::Twist);
	AnanseFeedback::AddNumber(Ananse->GetWorld(), From + FVector(0.f, 0.f, 200.f), Shout, FLinearColor(1.f, 0.82f, 0.3f), 1.8f);
	Ananse->LastTwistOutcome = static_cast<uint8>(Outcome);

	UE_LOG(LogAnanse, Log, TEXT("Twist on %s: %s"), *Broken->GetName(), *UEnum::GetValueAsString(Outcome));
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}
