// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseRiverCurrent.generated.h"

class UBoxComponent;

/** River current: pushes every character standing in it downstream (along the actor's forward) */
UCLASS()
class ANANSE_API AAnanseRiverCurrent : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Box;

public:

	AAnanseRiverCurrent();

	/** Push in cm/s^2 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Current")
	float Strength = 2600.f;

	UFUNCTION(BlueprintCallable, Category="Current")
	void SetExtent(const FVector& HalfExtent);

	virtual void Tick(float DeltaSeconds) override;
};
