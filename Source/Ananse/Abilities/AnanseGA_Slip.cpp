// Legend of Ananse

#include "AnanseGA_Slip.h"
#include "AnanseArt.h"
#include "AnanseCharacter.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "AnanseSilkPullComponent.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "Abilities/Tasks/AbilityTask_ApplyRootMotionConstantForce.h"
#include "GameFramework/CharacterMovementComponent.h"

UAnanseGA_Slip::UAnanseGA_Slip()
{
	InstancingPolicy = EGameplayAbilityInstancingPolicy::InstancedPerActor;
	NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;
}

const FGameplayTagContainer* UAnanseGA_Slip::GetCooldownTags() const
{
	// Built at runtime: native tags are not ready when class defaults are constructed
	if (CooldownTagContainer.IsEmpty())
	{
		CooldownTagContainer.AddTag(AnanseGameplayTags::Cooldown_Slip);
	}
	return &CooldownTagContainer;
}

void UAnanseGA_Slip::ApplyCooldown(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo) const
{
	if (UAbilitySystemComponent* ASC = ActorInfo ? ActorInfo->AbilitySystemComponent.Get() : nullptr)
	{
		AnanseEffects::ApplyTimedTag(ASC, ASC, AnanseGameplayTags::Cooldown_Slip, CooldownTime);
	}
}

bool UAnanseGA_Slip::CanActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayTagContainer* SourceTags, const FGameplayTagContainer* TargetTags, FGameplayTagContainer* OptionalRelevantTags) const
{
	if (!Super::CanActivateAbility(Handle, ActorInfo, SourceTags, TargetTags, OptionalRelevantTags))
	{
		return false;
	}
	const AAnanseCharacter* Ananse = ActorInfo ? Cast<AAnanseCharacter>(ActorInfo->AvatarActor.Get()) : nullptr;
	if (!Ananse)
	{
		return false;
	}
	// No slipping mid-zip
	const UAnanseSilkPullComponent* Silk = Ananse->GetSilkPullComponent();
	return !(Silk && Silk->IsZipping());
}

void UAnanseGA_Slip::ActivateAbility(const FGameplayAbilitySpecHandle Handle, const FGameplayAbilityActorInfo* ActorInfo, const FGameplayAbilityActivationInfo ActivationInfo, const FGameplayEventData* TriggerEventData)
{
	if (!CommitAbility(Handle, ActorInfo, ActivationInfo))
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(ActorInfo->AvatarActor.Get());
	UAbilitySystemComponent* ASC = ActorInfo->AbilitySystemComponent.Get();
	if (!Ananse || !ASC)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}

	// Direction: current movement input, else a back-step
	FVector Direction = Ananse->GetPendingMovementInputVector();
	if (Direction.SizeSquared() < 0.01f)
	{
		Direction = Ananse->GetCharacterMovement()->GetLastInputVector();
	}
	Direction.Z = 0.f;
	if (Direction.SizeSquared() < 0.01f)
	{
		Direction = -Ananse->GetActorForwardVector();
	}
	Direction = Direction.GetSafeNormal2D();

	Ananse->NotifySlipStarted();
	{
		// The body dodges the way the slip goes: back, left, right, or a roll when moving forward
		const FVector Local = Ananse->GetActorRotation().UnrotateVector(Direction);
		AnanseArt::EMove Dodge = AnanseArt::EMove::SlipBack;
		if (Local.X > 0.5f) { Dodge = AnanseArt::EMove::SlipForward; }
		else if (Local.Y > 0.5f) { Dodge = AnanseArt::EMove::SlipRight; }
		else if (Local.Y < -0.5f) { Dodge = AnanseArt::EMove::SlipLeft; }
		AnanseArt::PlayMove(Ananse, Dodge, SlipDuration + 0.25f, 1, 0.05f, 0.2f);
	}
	AnanseEffects::ApplyTimedTag(ASC, ASC, AnanseGameplayTags::State_Invulnerable, InvulnerableTime);
	AnanseEffects::ApplyTimedTag(ASC, ASC, AnanseGameplayTags::State_Slip_Perfect, PerfectWindow);

	UAbilityTask_ApplyRootMotionConstantForce* Move = UAbilityTask_ApplyRootMotionConstantForce::ApplyRootMotionConstantForce(
		this, TEXT("Slip"), Direction, SlipDistance / SlipDuration, SlipDuration,
		false, nullptr, ERootMotionFinishVelocityMode::ClampVelocity, FVector::ZeroVector, 150.f, true);
	if (!Move)
	{
		EndAbility(Handle, ActorInfo, ActivationInfo, true, true);
		return;
	}
	Move->OnFinish.AddDynamic(this, &UAnanseGA_Slip::HandleSlipFinished);
	Move->ReadyForActivation();

	UE_LOG(LogAnanse, Log, TEXT("Slip towards %s"), *Direction.ToCompactString());
}

void UAnanseGA_Slip::HandleSlipFinished()
{
	EndAbility(CurrentSpecHandle, CurrentActorInfo, CurrentActivationInfo, true, false);
}
