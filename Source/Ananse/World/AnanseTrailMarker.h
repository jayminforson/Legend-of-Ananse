// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseTrailMarker.generated.h"

class UStaticMeshComponent;
class UPointLightComponent;

/** A glowing silk-thread waypoint: a small floating orb with a light, marking the way on */
UCLASS()
class ANANSE_API AAnanseTrailMarker : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Orb;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UPointLightComponent> Light;

public:

	AAnanseTrailMarker();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Trail")
	FLinearColor Color = FLinearColor(0.85f, 0.95f, 1.f);

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;

private:

	float Phase = 0.f;
	FVector Base = FVector::ZeroVector;
};
