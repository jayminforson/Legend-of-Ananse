// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseSilkBind.generated.h"

class UCableComponent;

UENUM(BlueprintType)
enum class EAnanseBindKind : uint8
{
	None,
	/** Two enemies tied together: pulled close, both stuck, Composure drained */
	EnemyToEnemy,
	/** Enemy tied to an anchor, the palm branch or the ground: stuck in place */
	EnemyToWorld,
	/** An explosive pot reeled in to an enemy */
	PotToEnemy,
	/** An object (bridge, counterweight) tied to an anchor */
	ObjectToAnchor
};

/**
 *  One silk bind between two actors: a silk line, a timer, and the effect of the kind of bind
 *  (enemies stuck with State.Bound and drained of Composure, pots reeled in). Destroys itself
 *  when the time is up.
 */
UCLASS(NotPlaceable)
class ANANSE_API AAnanseSilkBind : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCableComponent> SilkLine;

public:

	AAnanseSilkBind();

	void Init(EAnanseBindKind InKind, AActor* InA, AActor* InB, AActor* InBinder, float InDuration);

	EAnanseBindKind GetKind() const { return Kind; }
	AActor* GetA() const { return A.Get(); }
	AActor* GetB() const { return B.Get(); }

	virtual void Tick(float DeltaSeconds) override;

private:

	void Drain(float DeltaSeconds);
	FVector EndPoint(const AActor* Actor) const;

	EAnanseBindKind Kind = EAnanseBindKind::None;
	TWeakObjectPtr<AActor> A;
	TWeakObjectPtr<AActor> B;
	TWeakObjectPtr<AActor> Binder;
	float TimeLeft = 0.f;
	float DrainAccumulator = 0.f;
	FVector PotStart = FVector::ZeroVector;
	float PotAlpha = 0.f;
};
