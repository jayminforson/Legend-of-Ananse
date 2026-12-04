// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnanseStaffComponent.generated.h"

class AAnanseStaffProjectile;
class UAbilitySystemComponent;

DECLARE_DYNAMIC_MULTICAST_DELEGATE(FAnanseStaffEvent);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAnanseStaffPinnedEvent, AActor*, PinnedTo);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnanseStaffHitEvent, AActor*, HitActor, bool, bOnReturn);

/**
 *  Throw and recall for Ananse's hooked staff.
 *  Throw aims at the lock-on target if there is one, otherwise where the camera points.
 *  Only one staff can be out; recall is always available while it is.
 */
UCLASS(ClassGroup=(Ananse), meta=(BlueprintSpawnableComponent))
class ANANSE_API UAnanseStaffComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAnanseStaffComponent();

	/** Throw the staff. Returns false if it is already out */
	UFUNCTION(BlueprintCallable, Category="Staff")
	bool ThrowStaff();

	/** Call the staff back. Returns false if it is already in hand */
	UFUNCTION(BlueprintCallable, Category="Staff")
	bool RecallStaff();

	UFUNCTION(BlueprintPure, Category="Staff")
	bool HasStaffInHand() const { return !ActiveStaff.IsValid(); }

	UFUNCTION(BlueprintPure, Category="Staff")
	AAnanseStaffProjectile* GetActiveStaff() const { return ActiveStaff.Get(); }

	/** World location of the throwing hand */
	UFUNCTION(BlueprintPure, Category="Staff")
	FVector GetHandLocation() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff")
	TSubclassOf<AAnanseStaffProjectile> StaffClass;

	/** Socket or bone on the owner's mesh the staff leaves from and returns to */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff")
	FName HandSocketName = TEXT("hand_r");

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Throw", meta=(ClampMin="0", Units="cm/s"))
	float ThrowSpeed = 3200.f;

	/** Farthest point the camera aim trace looks for something to aim at */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Throw", meta=(ClampMin="0", Units="cm"))
	float MaxAimDistance = 6000.f;

	/** If the staff hits nothing for this long it comes back by itself */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Throw", meta=(ClampMin="0.1", Units="s"))
	float MaxFlightTime = 1.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Recall", meta=(ClampMin="0", Units="cm/s"))
	float ReturnSpeed = 2800.f;

	/** Composure removed from an enemy the staff pins */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Effects", meta=(ClampMin="0"))
	float PinComposureDamage = 25.f;

	/** Stun length when pinned (State.Pinned) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Effects", meta=(ClampMin="0", Units="s"))
	float PinStunDuration = 1.5f;

	/** Composure removed from each enemy the returning staff passes through */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Staff|Effects", meta=(ClampMin="0"))
	float RecallComposureDamage = 10.f;

	UPROPERTY(BlueprintAssignable, Category="Staff")
	FAnanseStaffEvent OnStaffThrown;

	UPROPERTY(BlueprintAssignable, Category="Staff")
	FAnanseStaffPinnedEvent OnStaffPinned;

	UPROPERTY(BlueprintAssignable, Category="Staff")
	FAnanseStaffHitEvent OnStaffHitEnemy;

	UPROPERTY(BlueprintAssignable, Category="Staff")
	FAnanseStaffEvent OnStaffRecalled;

	UPROPERTY(BlueprintAssignable, Category="Staff")
	FAnanseStaffEvent OnStaffCaught;

	// Called by the projectile
	void NotifyStaffPinned(AActor* PinnedTo, bool bIsEnemy);
	void NotifyStaffHitOnReturn(AActor* HitActor);
	void NotifyStaffCaught(AAnanseStaffProjectile* Staff);

protected:

	virtual void EndPlay(const EEndPlayReason::Type EndPlayReason) override;

private:

	FVector ComputeAimPoint(const FVector& From) const;
	UAbilitySystemComponent* GetOwnerASC() const;

	TWeakObjectPtr<AAnanseStaffProjectile> ActiveStaff;
};
