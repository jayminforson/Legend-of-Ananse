// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseHungryGhost.h"
#include "AnanseGraveKeeper.generated.h"

/**
 *  The Grave-Keeper Wraith: the Prologue's mid-point elite. A bigger, tougher hungry ghost
 *  with two attack patterns - a quick claw swipe, and every third attack a wide grave slam
 *  with a long wind-up and too much reach to walk away from: it must be slipped.
 *  Shrugs off staff pins quickly. Has a boss Health bar on the HUD while it is fighting.
 */
UCLASS()
class ANANSE_API AAnanseGraveKeeper : public AAnanseHungryGhost
{
	GENERATED_BODY()

public:

	AAnanseGraveKeeper();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grave-Keeper")
	FText DisplayName = NSLOCTEXT("Ananse", "GraveKeeper", "Grave-Keeper Wraith");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grave-Keeper")
	float MaxHealthValue = 300.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grave-Keeper")
	float MaxComposureValue = 200.f;

	/** Every Nth attack is the grave slam */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grave-Keeper")
	int32 SlamEvery = 3;

	/** Pins only hold this long */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Grave-Keeper", meta=(Units="s"))
	float PinResistTime = 0.4f;

	/** True while the current/last attack is the slam */
	UFUNCTION(BlueprintPure, Category="Grave-Keeper")
	bool IsSlamming() const { return bSlam; }

	/** Make the next attack the slam (tests) */
	void ForceSlamNext() { AttackCount = SlamEvery - 1; }

	virtual bool PerformAttack() override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> LanternMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UPointLightComponent> LanternLight;

protected:

	virtual void BeginPlay() override;
	virtual void OnPinnedChanged(bool bPinned) override;
	virtual void ResetEnemy() override;
	virtual void OnArtMeshApplied() override;
	virtual int32 GetAttackClip() const override;

private:

	void ApplyStats();

	int32 AttackCount = 0;
	bool bSlam = false;
	FTimerHandle PinResistTimer;
};
