// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseCombat.generated.h"

UENUM(BlueprintType)
enum class EAnanseAttackOutcome : uint8
{
	/** Target was out of reach */
	Missed,
	/** Damage applied */
	Hit,
	/** Target was invulnerable (slipping) */
	Slipped,
	/** Attack would have landed in the opening of a slip */
	PerfectSlip
};

DECLARE_MULTICAST_DELEGATE_FourParams(FAnanseAttackResolved, AActor* /*Attacker*/, AActor* /*Target*/, EAnanseAttackOutcome /*Outcome*/, float /*TimeDilationAfter*/);

/** Tunables for the perfect-slip reward */
USTRUCT(BlueprintType)
struct ANANSE_API FAnansePerfectSlipSettings
{
	GENERATED_BODY()

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perfect Slip")
	float TimeDilation = 0.25f;

	/** Real-time length of the slow motion */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perfect Slip", meta=(Units="s"))
	float SlowMoTime = 0.3f;

	/** How long the attacker stays threaded */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perfect Slip", meta=(Units="s"))
	float ThreadedTime = 4.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Perfect Slip")
	float ComposureDrain = 10.f;
};

/** Shared rules for enemy attacks against Ananse: hit, slip or perfect slip */
namespace AnanseCombat
{
	/**
	 * Resolve one enemy attack. InReach tells whether a point is inside the attack.
	 * Perfect slip: the target is in its perfect-slip window and the spot where it started
	 * slipping is in reach (the attack would have hit). The attacker is threaded, loses
	 * Composure and time slows briefly.
	 */
	ANANSE_API EAnanseAttackOutcome ResolveEnemyAttack(AActor* Attacker, AActor* Target, float Damage, TFunctionRef<bool(const FVector&)> InReach, const FAnansePerfectSlipSettings& Settings = FAnansePerfectSlipSettings());

	/** Fires after every resolved attack (not for misses) */
	ANANSE_API FAnanseAttackResolved& OnAttackResolved();

	ANANSE_API const TCHAR* OutcomeName(EAnanseAttackOutcome Outcome);
}
