// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseBindTarget.h"
#include "AnanseLockOnTarget.h"
#include "AnanseBindBridge.generated.h"

class UStaticMeshComponent;

/**
 *  A raised plank (a cut raffia-palm trunk) on a hinge. Silk-bind it to the anchor on the far
 *  bank and it swings down to make a bridge. Stays down once lowered.
 */
UCLASS()
class ANANSE_API AAnanseBindBridge : public AActor, public IAnanseBindTarget, public IAnanseLockOnTarget
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Hinge;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Plank;

public:

	AAnanseBindBridge();

	/** Plank length (cm), running along the actor's forward */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bridge")
	float Length = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Bridge")
	float RaisedAngle = 75.f;

	UFUNCTION(BlueprintPure, Category="Bridge")
	bool IsLowered() const { return bLowered && Alpha >= 1.f; }

	//~ IAnanseBindTarget
	virtual bool CanBeBound() const override { return !bLowered; }
	virtual bool OnSilkBound(AActor* Partner, AActor* Binder) override;

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override { return !bLowered; }

	virtual void Tick(float DeltaSeconds) override;
	virtual void OnConstruction(const FTransform& Transform) override;

private:

	void ApplyAngle(float Angle);

	bool bLowered = false;
	float Alpha = 0.f;
};
