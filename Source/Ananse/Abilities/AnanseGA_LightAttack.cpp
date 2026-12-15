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
#include "AnanseCombo.h"
#include "GameFramework/CharacterMovementComponent.h"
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
		AnanseEffects::ApplyTimedTag(ASC, ASC, AnanseGameplayTags::Cooldown_Melee, bHeavy ? HeavyCooldown : SwingCooldown);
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

	// Which move: by the string so far (Square presses within ComboWindow of each other), the button, the air, and
	// whether a Slip just happened (see AnanseCombo)
	const double Now = World->GetTimeSeconds();
	const bool bChained = (Now - Ananse->LastMeleeTime <= ComboWindow);
	const int32 LightsSoFar = bChained ? Ananse->LightsInString : 0;
	const bool bAirborne = Ananse->GetCharacterMovement() && Ananse->GetCharacterMovement()->IsFalling();
	const bool bAfterSlip = (Now - Ananse->LastSlipTime <= AnanseCombo::KickWindow);
	const FAnanseComboMove& Move = AnanseCombo::Resolve(LightsSoFar >= 4 && !bHeavy ? 0 : LightsSoFar, bHeavy, bAirborne, bAfterSlip);
	const bool bLightString = Move.Id[0] == TEXT('L');
	Ananse->LightsInString = bLightString ? (LightsSoFar >= 4 ? 1 : LightsSoFar + 1) : 0;
	Ananse->MeleeComboIndex = bLightString ? Ananse->LightsInString - 1 : 0;
	Ananse->LastMeleeTime = Now;
	Ananse->LastMoveId = Move.Id;
	const int32 Step = Move.TuningStep;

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

	Ananse->PlayComboMove(Move);
	AnanseFeedback::PlaySfx(Ananse, AnanseFeedback::ESfx::Swing, Move.bHeavy || Step == 2 ? 1.f : 0.7f);
	if (Move.Clip == AnanseArt::EMove::AirSlam)
	{
		Ananse->LaunchCharacter(FVector(0.f, 0.f, -1400.f), false, true); // drive down into the slam
	}
	else if (Move.Clip == AnanseArt::EMove::Kick)
	{
		Ananse->LaunchCharacter(Ananse->GetActorForwardVector() * 1600.f, true, false); // spring back in off the slip
	}

	const FVector Forward = Ananse->GetActorForwardVector();
	const FVector Start = Ananse->GetActorLocation() + Forward * 40.f;
	const FVector End = Ananse->GetActorLocation() + Forward * Move.Reach;

	TArray<FHitResult> Hits;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseLightAttack), false, Ananse);
	World->SweepMultiByObjectType(Hits, Start, End, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(Move.Radius), Params);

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
		AnanseEffects::ApplyHealthDamage(ASC, Enemy->GetAbilitySystemComponent(), Tuning.GetMeleeHealth(Step) * Move.HealthScale);
		AnanseEffects::ApplyComposureDamage(ASC, Enemy->GetAbilitySystemComponent(), Tuning.GetMeleeComposure(Step) * Move.ComposureScale);
		Enemy->ReactToHit(Ananse->GetActorLocation(), Move.Knockback);
		if (Move.LaunchZ > 0.f && Enemy->KnockbackScale > 0.f && !Enemy->IsDefeated())
		{
			Enemy->LaunchCharacter(FVector(0.f, 0.f, Move.LaunchZ), false, true);
		}
	}
	if (Struck.Num() > 0)
	{
		AnanseFeedback::PlaySfx(Ananse, AnanseFeedback::ESfx::Hit);
	}
	Ananse->LastMeleeHits = Struck.Num();

	UE_LOG(LogAnanse, Log, TEXT("MOVE %s (%s): hit %d"), Move.Id, Move.Name, Struck.Num());
	UE_LOG(LogAnanse, Log, TEXT("Light attack %d/4: hit %d"), Ananse->MeleeComboIndex + 1, Struck.Num());
	EndAbility(Handle, ActorInfo, ActivationInfo, true, false);
}

UAnanseGA_HeavyAttack::UAnanseGA_HeavyAttack()
{
	bHeavy = true;
}
