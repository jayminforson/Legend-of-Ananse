// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnanseSilkPullComponent.generated.h"

class AAnanseSilkAnchor;
class AAnanseSilkLever;
class AAnanseEnemyBase;
class UCableComponent;

UENUM(BlueprintType)
enum class EAnanseSilkPullResult : uint8
{
	None,
	Zip,
	YankEnemy,
	PullLever
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnanseSilkPullEvent, EAnanseSilkPullResult, Kind, AActor*, Target);

/**
 *  Silk Pull. Authored targets only, no free physics:
 *  - Silk anchor (locked, or in the aim cone and range): Ananse zips along a timed arc to its landing point.
 *  - Enemy (locked): yanked a set distance towards Ananse and loses Composure. A yank can carry
 *    an enemy off a ledge into a hazard.
 *  - Silk lever (locked): pulled, firing its event.
 *  A silk line is shown from Ananse's hand to the target while pulling.
 */
UCLASS(ClassGroup=(Ananse), meta=(BlueprintSpawnableComponent))
class ANANSE_API UAnanseSilkPullComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAnanseSilkPullComponent();

	/** Pull on the best target. Returns what happened */
	UFUNCTION(BlueprintCallable, Category="Silk")
	EAnanseSilkPullResult SilkPull();

	UFUNCTION(BlueprintPure, Category="Silk")
	bool IsZipping() const { return bZipping; }

	/** Anchor that a pull would zip to right now without lock-on (nullptr if none) */
	UFUNCTION(BlueprintPure, Category="Silk")
	AAnanseSilkAnchor* FindAnchorInAim() const;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Zip", meta=(ClampMin="0", Units="cm"))
	float AnchorRange = 2000.f;

	/** Half-angle of the aim cone for unlocked anchor pulls */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Zip", meta=(ClampMin="1", ClampMax="90", Units="deg"))
	float AnchorAimHalfAngle = 35.f;

	/** With nothing in aim, a visible anchor this close is used anyway (forgiving for players) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Zip", meta=(Units="cm"))
	float NearbyAnchorRange = 1300.f;

	/** With nothing locked or in aim, a visible lever this close is pulled */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Lever", meta=(Units="cm"))
	float NearbyLeverRange = 900.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Zip", meta=(ClampMin="1", Units="cm/s"))
	float ZipSpeed = 2200.f;

	/** Height of the zip arc above the straight line, as a fraction of the distance */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Zip", meta=(ClampMin="0", ClampMax="1"))
	float ZipArc = 0.15f;

	/** Enemies farther than this can't be yanked */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Yank", meta=(ClampMin="0", Units="cm"))
	float YankRange = 2000.f;

	/** How far a yanked enemy travels towards Ananse */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Yank", meta=(ClampMin="0", Units="cm"))
	float YankDistance = 550.f;

	/** Yanked enemies never come closer than this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Yank", meta=(ClampMin="0", Units="cm"))
	float YankStopDistance = 180.f;

	/** Upward speed of the yank hop; sets how long the enemy is airborne */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Yank", meta=(ClampMin="0", Units="cm/s"))
	float YankLift = 350.f;

	/** A threaded enemy (after a perfect slip) can be yanked from this far, with no lock needed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Yank", meta=(ClampMin="0", Units="cm"))
	float ThreadedRange = 4000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk|Lever", meta=(ClampMin="0", Units="cm"))
	float LeverRange = 2000.f;

	/** How long the silk line stays visible after a yank or lever pull */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk", meta=(ClampMin="0", Units="s"))
	float LineShowTime = 0.35f;

	UPROPERTY(BlueprintAssignable, Category="Silk")
	FAnanseSilkPullEvent OnSilkPull;

	/** Fires when a zip lands */
	UPROPERTY(BlueprintAssignable, Category="Silk")
	FAnanseSilkPullEvent OnZipFinished;

	virtual void TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction) override;

protected:

	virtual void BeginPlay() override;

private:

	bool StartZip(AAnanseSilkAnchor* Anchor);
	bool YankEnemy(AAnanseEnemyBase* Enemy, bool bFree = false);

	/** Nearest enemy tied by a perfect-slip thread (State.Threaded), if any */
	AAnanseEnemyBase* FindThreadedEnemy() const;
	bool PullLever(AAnanseSilkLever* Lever);
	void ShowLine(AActor* Target, float Duration);
	void HideLine();
	void FinishZip();
	bool HasLineOfSight(const AActor* Target, const FVector& To) const;
	FVector GetHandLocation() const;

	UPROPERTY(Transient)
	TObjectPtr<UCableComponent> SilkLine;

	TWeakObjectPtr<AActor> LineTarget;
	float LineTimeLeft = 0.f;

	// Zip state
	TWeakObjectPtr<AAnanseSilkAnchor> ZipAnchor;
	FVector ZipStart = FVector::ZeroVector;
	FVector ZipEnd = FVector::ZeroVector;
	float ZipElapsed = 0.f;
	float ZipDuration = 0.f;
	bool bZipping = false;
};
