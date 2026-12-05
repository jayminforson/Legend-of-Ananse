// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "AnanseSilkBind.h"
#include "AnanseSilkBindComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_ThreeParams(FAnanseBindEvent, EAnanseBindKind, Kind, AActor*, Source, AActor*, Partner);

/**
 *  Silk Bind (Act I unlock; G / L2): ties the target - the lock-on target, or the best thing in aim -
 *  to whatever suits it nearby:
 *    enemy  -> another enemy (tied together), else an explosive pot (reeled in to it),
 *              else an anchor / the palm branch / the ground (stuck in place);
 *    pot    -> the nearest enemy (reeled in to it);
 *    object -> the nearest silk anchor (bridges, counterweights: IAnanseBindTarget).
 *  Binds are timed and drain Composure. A short cooldown between binds.
 */
UCLASS(ClassGroup=(Ananse), meta=(BlueprintSpawnableComponent))
class ANANSE_API UAnanseSilkBindComponent : public UActorComponent
{
	GENERATED_BODY()

public:

	UAnanseSilkBindComponent();

	/** Bind now. Returns what kind of bind was made (None if nothing could be bound) */
	UFUNCTION(BlueprintCallable, Category="Silk")
	EAnanseBindKind Bind();

	/** Unlocked from Act I on */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk")
	bool bUnlocked = true;

	/** Targets farther than this from Ananse can't be bound */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk", meta=(Units="cm"))
	float BindReach = 1600.f;

	/** Partners farther than this from the target aren't considered */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk", meta=(Units="cm"))
	float PartnerRange = 1000.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Silk", meta=(Units="s"))
	float Cooldown = 1.0f;

	UPROPERTY(BlueprintAssignable, Category="Silk")
	FAnanseBindEvent OnBind;

	/** The most recent bind (for UI and tests) */
	AAnanseSilkBind* GetLastBind() const { return LastBind.Get(); }

private:

	AActor* PickSource() const;
	bool IsBindable(const AActor* Actor) const;

	TWeakObjectPtr<AAnanseSilkBind> LastBind;
	double LastBindTime = -100.0;
};
