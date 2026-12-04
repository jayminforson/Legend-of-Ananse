// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseLockOnTarget.h"
#include "AnanseTwistHazard.h"
#include "AnanseExplosivePot.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnansePotExploded, AAnanseExplosivePot*, Pot, AActor*, SetOffBy);

/**
 *  A clay pot of palm-oil fire. Explodes when the staff hits it, when a thrown or flung enemy
 *  lands on it, or when another pot's blast reaches it: radial Health and heavy Composure
 *  damage plus knockback. Lockable, and a Twist hazard (broken enemies can be thrown into it).
 *  Respawns after RespawnTime.
 */
UCLASS()
class ANANSE_API AAnanseExplosivePot : public AActor, public IAnanseLockOnTarget, public IAnanseTwistHazard
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> Collision;

	/** Catches thrown enemies landing on the pot */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> PotMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> LidMesh;

	/** Placeholder blast: an expanding glowing sphere */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BlastMesh;

public:

	AAnanseExplosivePot();

	UFUNCTION(BlueprintCallable, Category="Pot")
	void Explode(AActor* SetOffBy);

	UFUNCTION(BlueprintCallable, Category="Pot")
	void Respawn();

	UFUNCTION(BlueprintPure, Category="Pot")
	bool HasExploded() const { return bExploded; }

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pot", meta=(Units="cm"))
	float BlastRadius = 400.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pot", meta=(Units="cm/s"))
	float KnockbackSpeed = 750.f;

	/** 0 = never respawn */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Pot", meta=(Units="s"))
	float RespawnTime = 10.f;

	UPROPERTY(BlueprintAssignable, Category="Pot")
	FAnansePotExploded OnExploded;

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override { return !bExploded; }

	//~ IAnanseTwistHazard
	virtual bool IsTwistHazardActive() const override { return !bExploded; }
	virtual float GetTwistHazardDistance(const FVector& Location) const override;
	virtual FVector GetTwistThrowPoint(const FVector& From) const override { return GetActorLocation(); }

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> BlastMaterial;

	bool bExploded = false;
	float BlastAge = -1.f;
	FTimerHandle RespawnTimer;
};
