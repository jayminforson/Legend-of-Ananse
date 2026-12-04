// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseStaffProjectile.generated.h"

class USphereComponent;
class UStaticMeshComponent;
class UProjectileMovementComponent;
class USplineComponent;
class UCableComponent;
class UAnanseStaffComponent;

UENUM(BlueprintType)
enum class EAnanseStaffState : uint8
{
	Flying,
	Pinned,
	Returning
};

/**
 *  Ananse's hooked staff once thrown.
 *  Flies straight, pins into whatever it hits (world or enemy), and on recall flies back
 *  to the hand along a curved spline, striking enemies it passes. A silk line (cable)
 *  connects it to Ananse's hand the whole time.
 */
UCLASS()
class ANANSE_API AAnanseStaffProjectile : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USphereComponent> Collision;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ShaftMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> HookMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UProjectileMovementComponent> ProjectileMovement;

	/** Silk line from the staff to Ananse's hand */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCableComponent> SilkLine;

	/** Curved path used when the staff is recalled (world space) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USplineComponent> ReturnPath;

public:

	AAnanseStaffProjectile();

	/** Launch from the current location. Called by the staff component right after spawning */
	void Launch(UAnanseStaffComponent* InOwnerComponent, const FVector& Direction, float Speed);

	/** Start flying back to the hand. Safe to call in any state */
	void BeginRecall();

	UFUNCTION(BlueprintPure, Category="Staff")
	EAnanseStaffState GetState() const { return State; }

	/** What the staff is stuck in, if pinned */
	UFUNCTION(BlueprintPure, Category="Staff")
	AActor* GetPinnedActor() const { return PinnedActor.Get(); }

	UFUNCTION(BlueprintPure, Category="Staff")
	USplineComponent* GetReturnPath() const { return ReturnPath; }

	/** Sideways bend of the return arc as a fraction of the return distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Recall", meta=(ClampMin="0", ClampMax="1"))
	float ReturnCurveAmount = 0.15f;

	/** Radius used to hit enemies on the way back */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Recall", meta=(ClampMin="0", Units="cm"))
	float ReturnHitRadius = 35.f;

	/** How deep the staff sinks into what it hits */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff", meta=(Units="cm"))
	float PinDepth = 12.f;

	virtual void Tick(float DeltaSeconds) override;

protected:

	UFUNCTION()
	void HandleProjectileStop(const FHitResult& Hit);

private:

	void TickReturn(float DeltaSeconds);
	void UpdateSilkLine();
	FVector GetHandLocation() const;

	TWeakObjectPtr<UAnanseStaffComponent> OwnerComponent;
	TWeakObjectPtr<AActor> PinnedActor;
	TSet<TWeakObjectPtr<AActor>> HitOnReturn;

	EAnanseStaffState State = EAnanseStaffState::Flying;
	float FlightTime = 0.f;
	float ReturnElapsed = 0.f;
	float ReturnDuration = 0.5f;
};
