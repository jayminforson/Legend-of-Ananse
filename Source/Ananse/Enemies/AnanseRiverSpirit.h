// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseHungryGhost.h"
#include "AnanseRiverSpirit.generated.h"

/** Mad river spirit (Act I): a water-blue ghost with a long, narrow water-lash swipe */
UCLASS()
class ANANSE_API AAnanseRiverSpirit : public AAnanseHungryGhost
{
	GENERATED_BODY()

public:
	AAnanseRiverSpirit();

protected:
	/** No begging bowl: a river spirit, not a hungry ghost */
	virtual void OnArtMeshApplied() override {}
};

/** Onini's brood (Act I): small, fast young snakes with a quick, weak lunge and little Health */
UCLASS()
class ANANSE_API AAnanseYoungSnake : public AAnanseHungryGhost
{
	GENERATED_BODY()

public:
	AAnanseYoungSnake();

protected:
	virtual void BeginPlay() override;
	virtual void OnArtMeshApplied() override {}
};
