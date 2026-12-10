// Legend of Ananse

#include "AnanseCombat.h"
#include "AnanseSettings.h"
#include "AnanseCharacter.h"
#include "AnanseGameplayEffects.h"
#include "AnanseComposureTuning.h"
#include "AnanseGameplayTags.h"
#include "AnanseAttributeSet.h"
#include "Ananse.h"
#include "AnanseFeedback.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Engine/World.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnanseCombat
{
	FAnanseAttackResolved& OnAttackResolved()
	{
		static FAnanseAttackResolved Delegate;
		return Delegate;
	}

	const TCHAR* OutcomeName(EAnanseAttackOutcome Outcome)
	{
		switch (Outcome)
		{
		case EAnanseAttackOutcome::Hit: return TEXT("Hit");
		case EAnanseAttackOutcome::Slipped: return TEXT("Slipped");
		case EAnanseAttackOutcome::PerfectSlip: return TEXT("PerfectSlip");
		case EAnanseAttackOutcome::Shielded: return TEXT("Shielded");
		default: return TEXT("Missed");
		}
	}

	static void StartSlowMo(UWorld* World, const FAnansePerfectSlipSettings& Settings)
	{
		if (!World || Settings.TimeDilation <= 0.f)
		{
			return;
		}
		UGameplayStatics::SetGlobalTimeDilation(World, Settings.TimeDilation);

		// Timers run in dilated game time: SlowMoTime real seconds = SlowMoTime * dilation game seconds
		static FTimerHandle RestoreHandle;
		World->GetTimerManager().SetTimer(RestoreHandle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get())
			{
				UGameplayStatics::SetGlobalTimeDilation(W, 1.f);
			}
		}), Settings.SlowMoTime * Settings.TimeDilation, false);
	}

	EAnanseAttackOutcome ResolveEnemyAttack(AActor* Attacker, AActor* Target, float Damage, TFunctionRef<bool(const FVector&)> InReach, const FAnansePerfectSlipSettings& Settings)
	{
		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Target);
		if (!TargetASC)
		{
			return EAnanseAttackOutcome::Missed;
		}
		UAbilitySystemComponent* AttackerASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Attacker);

		EAnanseAttackOutcome Outcome = EAnanseAttackOutcome::Missed;

		AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(Target);
		const bool bPerfectWindow = TargetASC->HasMatchingGameplayTag(AnanseGameplayTags::State_Slip_Perfect);
		if (bPerfectWindow && Ananse && InReach(Ananse->GetSlipStartLocation()))
		{
			Outcome = EAnanseAttackOutcome::PerfectSlip;
			if (AttackerASC)
			{
				AnanseEffects::ApplyTimedTag(TargetASC, AttackerASC, AnanseGameplayTags::State_Threaded, Settings.ThreadedTime);
				AnanseEffects::ApplyComposureDamage(TargetASC, AttackerASC, UAnanseComposureTuning::Get(Target).PerfectSlip);
			}
			StartSlowMo(Target->GetWorld(), Settings);
			AnanseFeedback::PlaySfx(Target, AnanseFeedback::ESfx::PerfectSlip);
			AnanseFeedback::AddNumber(Target->GetWorld(), Attacker->GetActorLocation() + FVector(0.f, 0.f, 190.f), TEXT("PERFECT SLIP"), FLinearColor(0.6f, 0.85f, 1.f), 1.3f);
		}
		else if (!InReach(Target->GetActorLocation()))
		{
			return EAnanseAttackOutcome::Missed;
		}
		else if (TargetASC->HasMatchingGameplayTag(AnanseGameplayTags::State_Invulnerable))
		{
			Outcome = EAnanseAttackOutcome::Slipped;
		}
		else if (Ananse && Ananse->IsGodMode())
		{
			Outcome = EAnanseAttackOutcome::Slipped;
		}
		else if (Ananse && Ananse->ConsumeTwistShield())
		{
			Outcome = EAnanseAttackOutcome::Shielded;
		}
		else
		{
			AnanseEffects::ApplyHealthDamage(AttackerASC, TargetASC, Ananse ? Damage * AnanseSettings::DamageTakenScale() : Damage);
			if (Ananse)
			{
				const float Max = FMath::Max(1.f, TargetASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute()));
				UE_LOG(LogAnanse, Log, TEXT("TUNEHIT %s %.1f%% of Ananse's health"), Attacker ? *Attacker->GetClass()->GetName() : TEXT("?"), 100.f * Damage * AnanseSettings::DamageTakenScale() / Max);
			}
			Outcome = EAnanseAttackOutcome::Hit;
			AnanseFeedback::PlaySfx(Target, AnanseFeedback::ESfx::Hurt);
			if (Ananse)
			{
				Ananse->AddCameraShake(6.f);
			}
		}

		const float Dilation = UGameplayStatics::GetGlobalTimeDilation(Target);
		UE_LOG(LogAnanse, Log, TEXT("%s attack on %s: %s"), *GetNameSafe(Attacker), *GetNameSafe(Target), OutcomeName(Outcome));
		OnAttackResolved().Broadcast(Attacker, Target, Outcome, Dilation);
		return Outcome;
	}
}
