// Legend of Ananse

#include "AnanseLockOnTarget.h"
#include "GameFramework/Actor.h"

FVector IAnanseLockOnTarget::GetLockOnLocation_Implementation() const
{
	const AActor* Actor = Cast<AActor>(_getUObject());
	return Actor ? Actor->GetActorLocation() : FVector::ZeroVector;
}

bool IAnanseLockOnTarget::CanBeLockedOn_Implementation() const
{
	return true;
}
