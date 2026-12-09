// Legend of Ananse

#include "AnanseNoise.h"
#include "Engine/World.h"

namespace AnanseNoise
{
	static TArray<FEvent> GEvents;
	static TWeakObjectPtr<UWorld> GWorld;

	void Report(const UObject* WorldContext, const FVector& Location, float Radius)
	{
		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		if (!World)
		{
			return;
		}
		if (GWorld.Get() != World)
		{
			GEvents.Reset();
			GWorld = World;
		}
		FEvent& E = GEvents.AddDefaulted_GetRef();
		E.Location = Location;
		E.Radius = Radius;
		E.Time = World->GetTimeSeconds();
		if (GEvents.Num() > 16)
		{
			GEvents.RemoveAt(0);
		}
	}

	bool Heard(const UObject* WorldContext, const FVector& Listener, double SinceTime, FVector& OutLocation)
	{
		UWorld* World = WorldContext ? WorldContext->GetWorld() : nullptr;
		if (!World || GWorld.Get() != World)
		{
			return false;
		}
		for (int32 i = GEvents.Num() - 1; i >= 0; --i)
		{
			const FEvent& E = GEvents[i];
			if (E.Time > SinceTime && FVector::DistSquared(E.Location, Listener) <= FMath::Square(E.Radius))
			{
				OutLocation = E.Location;
				return true;
			}
		}
		return false;
	}
}
