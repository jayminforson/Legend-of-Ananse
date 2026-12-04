// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AnanseLockOnTarget.generated.h"

UINTERFACE(MinimalAPI, BlueprintType)
class UAnanseLockOnTarget : public UInterface
{
	GENERATED_BODY()
};

/**
 *  Anything Ananse can lock on to: enemies, silk anchors, traps.
 *  Implement in C++ or Blueprint.
 */
class ANANSE_API IAnanseLockOnTarget
{
	GENERATED_BODY()

public:

	/** World point the camera and reticle aim at */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Lock-On")
	FVector GetLockOnLocation() const;

	/** False when the target should not be picked or should drop lock (dead, hidden, used up) */
	UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category="Lock-On")
	bool CanBeLockedOn() const;

	/** Default: the actor's origin */
	virtual FVector GetLockOnLocation_Implementation() const;

	/** Default: always lockable */
	virtual bool CanBeLockedOn_Implementation() const;
};
