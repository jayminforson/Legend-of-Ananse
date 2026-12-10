// Legend of Ananse

#pragma once

#include "CoreMinimal.h"

/**
 *  Sounds enemies can hear: Ananse's strikes, staff throws and landings, slips, pots going off.
 *  Kept as a short list of recent events (location, how far it carries, when); the ghost AI checks
 *  it each tick and goes to investigate what it heard.
 */
namespace AnanseNoise
{
	struct FEvent
	{
		FVector Location = FVector::ZeroVector;
		float Radius = 0.f;
		double Time = 0.0;
	};

	/** Report a sound (Radius in cm: how far away it can be heard) */
	ANANSE_API void Report(const UObject* WorldContext, const FVector& Location, float Radius);

	/** The most recent sound within its radius of Listener heard since SinceTime, if any */
	ANANSE_API bool Heard(const UObject* WorldContext, const FVector& Listener, double SinceTime, FVector& OutLocation);
}
