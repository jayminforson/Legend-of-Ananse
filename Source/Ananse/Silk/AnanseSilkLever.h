// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseLockOnTarget.h"
#include "AnanseSilkLever.generated.h"

class UStaticMeshComponent;
class USceneComponent;
class AAnanseGate;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnanseLeverPulled, AAnanseSilkLever*, Lever, AActor*, PulledBy);

/** A lever Ananse can lock on to and yank with silk. Fires OnPulled and can open a linked gate */
UCLASS()
class ANANSE_API AAnanseSilkLever : public AActor, public IAnanseLockOnTarget
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> HandlePivot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> HandleMesh;

public:

	AAnanseSilkLever();

	/** Pull the lever. Returns false if it was already pulled (one-shot) */
	UFUNCTION(BlueprintCallable, Category="Lever")
	bool Pull(AActor* PulledBy);

	UFUNCTION(BlueprintPure, Category="Lever")
	bool IsPulled() const { return bPulled; }

	/** Gate opened when the lever is pulled (optional) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lever")
	TObjectPtr<AAnanseGate> LinkedGate;

	UPROPERTY(BlueprintAssignable, Category="Lever")
	FAnanseLeverPulled OnPulled;

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override { return !bPulled; }

protected:
	virtual void BeginPlay() override;

private:

	bool bPulled = false;
};
