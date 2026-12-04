// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseTwistHazard.h"
#include "AnanseKillVolume.generated.h"

class UBoxComponent;

/**
 *  Hazard volume (pits, drops off ledges). Enemies entering it are defeated;
 *  the player is returned to a player start.
 */
UCLASS()
class ANANSE_API AAnanseKillVolume : public AActor, public IAnanseTwistHazard
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Box;

public:

	AAnanseKillVolume();

	/** Half size of the volume */
	UFUNCTION(BlueprintCallable, Category="Kill Volume")
	void SetExtent(const FVector& HalfExtent);

	/** Twists can throw broken enemies into this volume. Turn off for catch-all safety volumes */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Kill Volume")
	bool bTwistHazard = true;

	//~ IAnanseTwistHazard
	virtual bool IsTwistHazardActive() const override { return bTwistHazard; }
	virtual float GetTwistHazardDistance(const FVector& Location) const override;
	virtual FVector GetTwistThrowPoint(const FVector& From) const override;

protected:

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
