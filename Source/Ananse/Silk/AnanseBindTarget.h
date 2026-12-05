// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "UObject/Interface.h"
#include "AnanseBindTarget.generated.h"

UINTERFACE(MinimalAPI, meta=(CannotImplementInterfaceInBlueprint))
class UAnanseBindTarget : public UInterface
{
	GENERATED_BODY()
};

/** An object the silk bind can tie to something (bridges, counterweights, the palm branch) */
class ANANSE_API IAnanseBindTarget
{
	GENERATED_BODY()

public:

	/** Can it be bound right now */
	virtual bool CanBeBound() const = 0;

	/** Tied to Partner by Binder. Return true if something happened */
	virtual bool OnSilkBound(AActor* Partner, AActor* Binder) = 0;
};
