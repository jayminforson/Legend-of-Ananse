// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseLockOnTarget.h"
#include "AnansePalmBranch.generated.h"

class UStaticMeshComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAnanseBranchProvoked, class AAnansePalmBranch*, Branch);

/**
 *  The fallen palm branch of the Onini story. Ananse taunts Onini that he is no longer than this
 *  branch: pin the staff into its tip (or Silk Pull it while locked on) and Onini stretches out
 *  along it to prove him wrong - then he can be bound to it.
 */
UCLASS()
class ANANSE_API AAnansePalmBranch : public AActor, public IAnanseLockOnTarget
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Trunk;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Tip;

public:

	AAnansePalmBranch();

	/** Branch length (cm) along the actor's forward */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Branch")
	float Length = 1200.f;

	/** Ananse provoked Onini with the branch */
	void Provoke(AActor* By);

	UPROPERTY(BlueprintAssignable, Category="Branch")
	FAnanseBranchProvoked OnProvoked;

	FVector GetStart() const { return GetActorLocation(); }
	FVector GetEnd() const { return GetActorLocation() + GetActorForwardVector() * Length; }

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override { return true; }

	virtual void OnConstruction(const FTransform& Transform) override;
};
