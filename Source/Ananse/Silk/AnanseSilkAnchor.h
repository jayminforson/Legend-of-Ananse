// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseLockOnTarget.h"
#include "AnanseSilkAnchor.generated.h"

class UStaticMeshComponent;
class USceneComponent;

/**
 *  An authored point Ananse can zip to with Silk Pull.
 *  Zips always end on LandingPoint, which designers place on a safe floor.
 */
UCLASS()
class ANANSE_API AAnanseSilkAnchor : public AActor, public IAnanseLockOnTarget
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

	/** Where Ananse's feet end up after a zip. Move it in the level */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta=(AllowPrivateAccess="true"))
	TObjectPtr<USceneComponent> LandingPoint;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UPointLightComponent> Glow;

public:

	AAnanseSilkAnchor();

	/** World location of the landing point (feet) */
	UFUNCTION(BlueprintPure, Category="Silk")
	FVector GetLandingLocation() const;

	/** Move the landing point (relative to the anchor), e.g. when the anchor hangs over a ledge's edge */
	UFUNCTION(BlueprintCallable, Category="Silk")
	void SetLandingOffset(const FVector& Offset);

	/** Disabled anchors can't be locked or zipped to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk")
	bool bEnabled = true;

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override { return bEnabled; }

protected:
	virtual void BeginPlay() override;
};
