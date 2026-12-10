// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AIController.h"
#include "AnanseGhostAIController.generated.h"

class AAnanseHungryGhost;

/**
 *  Brain for AAnanseHungryGhost: patrol -> notice -> chase -> telegraphed swipe -> recover,
 *  and stunned whenever pinned, staggered, held, thrown or broken.
 *  A small C++ state machine for now; it maps one-to-one onto a StateTree when the enemy
 *  roster grows (states = StateTree states, the checks below = transitions).
 *  Moves by steering (no nav mesh needed in the open arena); the ghost's movement
 *  component refuses to walk off ledges.
 */
UCLASS()
class ANANSE_API AAnanseGhostAIController : public AAIController
{
	GENERATED_BODY()

public:

	AAnanseGhostAIController();

	virtual void Tick(float DeltaSeconds) override;

	/** Freeze this brain (used by debug tools and scripted tests) */
	UFUNCTION(BlueprintCallable, Category="Ghost")
	void SetAIPaused(bool bPaused);

	UFUNCTION(BlueprintPure, Category="Ghost")
	bool IsAIPaused() const { return bAIPaused; }

	/** Pause or resume every ghost brain in the world */
	static void SetAllGhostsPaused(UWorld* World, bool bPaused);

private:

	void MoveTowards(AAnanseHungryGhost* Ghost, const FVector& Location);
	void SteerTowards(AAnanseHungryGhost* Ghost, const FVector& Location, float Scale);
	void FaceTowards(AAnanseHungryGhost* Ghost, const FVector& Location, float DeltaSeconds);

	float LastSeenTime = -100.f;
	double LastHeardTime = 0.0;
	FVector NoiseLocation = FVector::ZeroVector;
	int32 FlankSlot = -1;

	bool bAIPaused = false;
	float StateTime = 0.f;
	int32 PatrolIndex = 0;
};
