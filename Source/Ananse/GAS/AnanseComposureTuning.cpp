// Legend of Ananse

#include "AnanseComposureTuning.h"
#include "AnanseGameMode.h"
#include "Engine/World.h"

const UAnanseComposureTuning& UAnanseComposureTuning::Get(const UObject* WorldContext)
{
	if (const UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr)
	{
		if (const AAnanseGameMode* GameMode = World->GetAuthGameMode<AAnanseGameMode>())
		{
			if (GameMode->ComposureTuning)
			{
				return *GameMode->ComposureTuning;
			}
		}
	}
	return *GetDefault<UAnanseComposureTuning>();
}
