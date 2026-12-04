// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AnanseTwistHazard.generated.h"

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UAnanseTwistHazard : public UInterface
{
	GENERATED_BODY()
};

/** Something a Twist can throw a broken enemy into: pits, ledges, later explosive pots */
class ANANSE_API IAnanseTwistHazard
{
	GENERATED_BODY()

public:

	/** Is this hazard live for Twists right now */
	virtual bool IsTwistHazardActive() const = 0;

	/** Distance from Location to the hazard */
	virtual float GetTwistHazardDistance(const FVector& Location) const = 0;

	/** Where to throw an enemy standing at From so it lands in the hazard */
	virtual FVector GetTwistThrowPoint(const FVector& From) const = 0;
};
