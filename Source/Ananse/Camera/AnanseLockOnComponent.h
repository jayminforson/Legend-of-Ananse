// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "Engine/EngineTypes.h"
#include "AnanseLockOnComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnanseLockOnTargetChanged, AActor*, NewTarget, AActor*, OldTarget);

/**
 *  Soft lock-on for Ananse.
 *  Picks the best IAnanseLockOnTarget in a view cone (by angle and distance), switches
 *  left/right between targets, keeps the controller facing the target, and breaks lock
 *  on distance, line-of-sight loss or when the target says it can no longer be locked.
 */
UCLASS(ClassGroup=(Ananse), meta=(BlueprintSpawnableComponent))
class ANANSE_API UAnanseLockOnComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAnanseLockOnComponent();

	/** Lock on to the best target, or release the current lock */
	UFUNCTION(BlueprintCallable, Category="Lock-On")
	void ToggleLockOn();

	/** Lock on to the best target in view. Returns false if none qualifies */
	UFUNCTION(BlueprintCallable, Category="Lock-On")
	bool TryLockOn();

	UFUNCTION(BlueprintCallable, Category="Lock-On")
	void ClearLockOn();

	/** Lock on to a specific target (must implement IAnanseLockOnTarget and be lockable). Returns false otherwise */
	UFUNCTION(BlueprintCallable, Category="Lock-On")
	bool LockOnTo(AActor* Target);

	/** Switch to the nearest target to the right (Direction > 0) or left (Direction < 0) of the current one */
	UFUNCTION(BlueprintCallable, Category="Lock-On")
	bool SwitchTarget(float Direction);

	UFUNCTION(BlueprintPure, Category="Lock-On")
	AActor* GetLockedTarget() const { return LockedTarget.Get(); }

	UFUNCTION(BlueprintPure, Category="Lock-On")
	bool IsLockedOn() const { return LockedTarget.IsValid(); }

	/** Point to aim at on the current target (zero if none) */
	UFUNCTION(BlueprintPure, Category="Lock-On")
	FVector GetLockedTargetLocation() const;

	UPROPERTY(BlueprintAssignable, Category="Lock-On")
	FAnanseLockOnTargetChanged OnTargetChanged;

	/** Targets farther than this are never picked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Acquire", meta=(ClampMin="0", Units="cm"))
	float AcquireDistance = 1800.f;

	/** Half-angle of the view cone used to pick targets */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Acquire", meta=(ClampMin="1", ClampMax="180", Units="deg"))
	float AcquireConeHalfAngle = 40.f;

	/** How much being near the screen centre matters vs. being close (0 = distance only, 1 = angle only) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Acquire", meta=(ClampMin="0", ClampMax="1"))
	float AngleWeight = 0.65f;

	/** Lock breaks when the target gets farther than this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Break", meta=(ClampMin="0", Units="cm"))
	float BreakDistance = 2400.f;

	/** Lock breaks after the target has been out of sight this long */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Break", meta=(ClampMin="0", Units="s"))
	float LineOfSightGraceTime = 0.75f;

	/** Channel used for line-of-sight traces */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On")
	TEnumAsByte<ECollisionChannel> LineOfSightChannel = ECC_Visibility;

	/** How fast the controller turns to face the target. 0 = don't steer the camera */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Camera", meta=(ClampMin="0"))
	float ControlRotationInterpSpeed = 8.f;

	/** Added to the pitch towards the target so the camera frames both characters */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On|Camera", meta=(Units="deg"))
	float PitchOffset = -8.f;

	UPROPERTY(EditAnywhere, Category="Lock-On|Debug")
	bool bDrawDebug = false;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	struct FCandidate
	{
		AActor* Actor = nullptr;
		FVector Location = FVector::ZeroVector;
		float Score = 0.f;
	};

	void SetTarget(AActor* NewTarget);
	void GatherCandidates(TArray<FCandidate>& OutCandidates, bool bRequireCone) const;
	bool GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const;
	bool HasLineOfSight(const AActor* Target, const FVector& TargetLocation) const;
	static bool IsValidTarget(const AActor* Actor);
	static FVector GetTargetLocation(const AActor* Actor);
	AController* GetOwnerController() const;

	TWeakObjectPtr<AActor> LockedTarget;
	float TimeOutOfSight = 0.f;
};
