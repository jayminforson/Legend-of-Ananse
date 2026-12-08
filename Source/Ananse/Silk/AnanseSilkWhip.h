// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseSilkWhip.generated.h"

class UCableComponent;

/**
 *  A short-lived silk thread from Ananse to a Twisted enemy, so the player sees the Twist happen:
 *  it whips a flung enemy across, trails one thrown into a hazard, and ties a shield to Ananse for
 *  as long as he holds it.
 */
UCLASS()
class ANANSE_API AAnanseSilkWhip : public AActor
{
	GENERATED_BODY()

public:

	AAnanseSilkWhip();

	static AAnanseSilkWhip* Spawn(UWorld* World, AActor* From, AActor* To, float Duration);

	virtual void Tick(float DeltaSeconds) override;

private:

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UCableComponent> Thread;

	TWeakObjectPtr<AActor> From;
	TWeakObjectPtr<AActor> To;
	float TimeLeft = 0.5f;
};
