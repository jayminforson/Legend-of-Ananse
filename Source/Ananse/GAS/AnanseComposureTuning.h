// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AnanseComposureTuning.generated.h"

/**
 *  Every Composure cost and rule in one place.
 *  PRD: tricks, not hits, drain Composure; at zero the enemy is open to a Twist.
 *  The class defaults are the shipped values; to tune, create a data asset of this class
 *  and assign it on the game mode (AAnanseGameMode::ComposureTuning).
 */
UCLASS(BlueprintType)
class ANANSE_API UAnanseComposureTuning : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	/** The tuning in use for this world: the game mode's asset, or the class defaults */
	static const UAnanseComposureTuning& Get(const UObject* WorldContext);

	// --- Tricks (heavy Composure drain) ---

	/** Staff pins an enemy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float StaffPin = 25.f;

	/** Returning staff passes through an enemy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float StaffRecallPass = 10.f;

	/** Silk Pull yanks an enemy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float SilkYank = 15.f;

	/** Attacker caught by a perfect slip */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float PerfectSlip = 10.f;

	/** Twist fling: lost by both the thrown enemy and the one it hits */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float TwistFlingImpact = 60.f;

	/** Silk bind: Composure drained per second from each bound enemy */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float BindDrainPerSecond = 8.f;

	/** Silk bind: Composure lost at once by two enemies tied together */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float BindTieTogether = 20.f;

	/** How long a silk bind holds */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks", meta=(Units="s"))
	float BindDuration = 4.f;

	/** Explosive pot blast: Composure lost by enemies caught in it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float PotBlastComposure = 50.f;

	/** Explosive pot blast: Health lost by enemies caught in it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float PotBlastHealthEnemy = 25.f;

	/** Explosive pot blast: Health lost by Ananse if he is caught in it */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tricks")
	float PotBlastHealthAnanse = 15.f;

	// --- Plain hits (light Composure drain, weak Health damage) ---

	/** Light staff combo: Composure per hit (1st, 2nd, 3rd) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee")
	TArray<float> MeleeComposure = { 5.f, 5.f, 10.f };

	/** Light staff combo: Health damage per hit (1st, 2nd, 3rd) */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Melee")
	TArray<float> MeleeHealth = { 5.f, 5.f, 10.f };

	// --- Recovery ---

	/** Seconds without losing Composure before it starts to come back */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery", meta=(Units="s"))
	float RegenDelay = 3.f;

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery")
	float RegenPerSecond = 12.f;

	/** A broken enemy pulls itself together (full Composure) after this long if not Twisted */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Recovery", meta=(Units="s"))
	float BrokenRecoverTime = 6.f;

	// --- Twist ---

	/** Twist reaches a broken enemy this close to Ananse */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Twist", meta=(Units="cm"))
	float TwistReach = 450.f;

	/** Other enemies and hazards this close to the broken enemy shape the Twist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Twist", meta=(Units="cm"))
	float TwistContextRange = 600.f;

	/** Stagger on the enemy hit by a flung one */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Twist", meta=(Units="s"))
	float TwistStaggerTime = 1.5f;

	/** How long a broken enemy is held as a shield */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Twist", meta=(Units="s"))
	float TwistShieldTime = 4.f;

	/** Odomankoma's Wake gained per Twist */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Twist")
	float TwistWakeGain = 25.f;

	float GetMeleeComposure(int32 ComboIndex) const { return MeleeComposure.IsValidIndex(ComboIndex) ? MeleeComposure[ComboIndex] : 0.f; }
	float GetMeleeHealth(int32 ComboIndex) const { return MeleeHealth.IsValidIndex(ComboIndex) ? MeleeHealth[ComboIndex] : 0.f; }
};
