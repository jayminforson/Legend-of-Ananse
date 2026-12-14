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

	/** Legacy push in cm/s^2: no longer used (DriftSpeed carries characters); kept for the map builder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Current")
	float Strength = 2600.f;

	/** Speed the current carries characters downstream (Ananse walks at 500) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="River", meta=(Units="cm/s"))
	float DriftSpeed = 520.f;

	/** Water surface height above the actor's origin: only characters whose feet are below it are carried */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="River", meta=(Units="cm"))
	float SurfaceOffset = 10.f;

	/** Ananse swept within this distance of the downstream end (the falls) is thrown back onto the bank instead */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="River", meta=(Units="cm"))
	float WashAshoreMargin = 450.f;

	/** Health the river costs Ananse when it throws him onto the bank (before the difficulty scale) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="River")
	float WashAshoreDamage = 15.f;

	/** The river throws Ananse back onto the bank he went in from, a little hurt (not a death) */
	void WashAshore(class AAnanseCharacter* Ananse, const TCHAR* Why);

	UFUNCTION(BlueprintCallable, Category="Current")
	void SetExtent(const FVector& HalfExtent);

	virtual void Tick(float DeltaSeconds) override;
private:
	TMap<TWeakObjectPtr<AActor>, FVector> StuckFrom;
	TMap<TWeakObjectPtr<AActor>, float> StuckTime;
};
