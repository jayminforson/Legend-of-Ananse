// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseKillVolume.generated.h"

class UBoxComponent;

/**
 *  Hazard volume (pits, drops off ledges). Enemies entering it are defeated;
 *  the player is returned to a player start.
 */
UCLASS()
class ANANSE_API AAnanseKillVolume : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Box;

public:

	AAnanseKillVolume();

	/** Half size of the volume */
	UFUNCTION(BlueprintCallable, Category="Kill Volume")
	void SetExtent(const FVector& HalfExtent);

protected:

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);
};
