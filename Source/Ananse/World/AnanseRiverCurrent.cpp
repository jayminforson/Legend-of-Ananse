// Legend of Ananse

#include "AnanseRiverCurrent.h"
#include "Components/BoxComponent.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"

AAnanseRiverCurrent::AAnanseRiverCurrent()
{
	PrimaryActorTick.bCanEverTick = true;
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(400.f, 2000.f, 200.f));
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->ShapeColor = FColor::Blue;
}

void AAnanseRiverCurrent::SetExtent(const FVector& HalfExtent)
{
	Box->SetBoxExtent(HalfExtent);
}

void AAnanseRiverCurrent::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	TArray<AActor*> Inside;
	Box->GetOverlappingActors(Inside, ACharacter::StaticClass());
	const FVector Push = GetActorForwardVector() * Strength;
	for (AActor* Actor : Inside)
	{
		if (UCharacterMovementComponent* Move = Cast<ACharacter>(Actor)->GetCharacterMovement())
		{
			if (Move->MovementMode != MOVE_None)
			{
				Move->AddForce(Push * Move->Mass);
			}
		}
	}
}
