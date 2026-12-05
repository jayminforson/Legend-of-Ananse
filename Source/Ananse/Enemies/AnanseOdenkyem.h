// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseHungryGhost.h"
#include "AnanseOdenkyem.generated.h"

/**
 *  Odenkyem the crocodile, Act I's mid-act elite (from the tale where Ananse escapes him), in grey
 *  box. Low and heavy, with a boss bar while fighting. Every other attack is a long, narrow LUNGE
 *  across the mud - the same pattern Onini opens with - so the player learns to sidestep or slip it
 *  before the boss. Between lunges, a short snapping bite. A Twist hurts him badly instead of
 *  finishing him.
 */
UCLASS()
class ANANSE_API AAnanseOdenkyem : public AAnanseHungryGhost
{
	GENERATED_BODY()

public:

	AAnanseOdenkyem();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Odenkyem")
	float MaxHealthValue = 260.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Odenkyem")
	float MaxComposureValue = 170.f;

	virtual bool PerformAttack() override;

	UFUNCTION(BlueprintPure, Category="Odenkyem")
	bool IsLunging() const { return bLunge; }

protected:

	virtual void BeginPlay() override;
	virtual void ResetEnemy() override;

private:

	void ApplyStats();

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Parts;

	int32 AttackCount = 0;
	bool bLunge = false;
};
