// Legend of Ananse

#include "AnanseRiverCurrent.h"
#include "AnanseCharacter.h"
#include "AnanseGameMode.h"
#include "Ananse.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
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
	// Carry everything inside downstream at DriftSpeed. A force would be eaten by walking friction and
	// braking; a swept offset can't be, and at more than walking speed nobody wades across.
	const FVector Drift = GetActorForwardVector() * DriftSpeed * DeltaSeconds;
	for (AActor* Actor : Inside)
	{
		const ACharacter* Character = Cast<ACharacter>(Actor);
		const UCharacterMovementComponent* Move = Character->GetCharacterMovement();
		// Only what is in the water: feet below the surface (not someone on the bridge above it)
		const float FeetZ = Character->GetActorLocation().Z - Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
		if (Move && Move->MovementMode != MOVE_None && FeetZ < GetActorLocation().Z + SurfaceOffset)
		{
			// Never stuck in the water: Ananse wedged somewhere (under the bridge, against a bank) for 4 s
			// is taken by the river, like going over the falls, and comes back at the last shrine
			if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(Actor))
			{
				FVector& Last = StuckFrom.FindOrAdd(Ananse);
				float& Still = StuckTime.FindOrAdd(Ananse);
				if (FVector::Dist2D(Last, Ananse->GetActorLocation()) < 30.f) { Still += DeltaSeconds; }
				else { Still = 0.f; Last = Ananse->GetActorLocation(); }
				if (Still > 4.f)
				{
					Still = 0.f;
					if (AAnanseGameMode* GM = GetWorld()->GetAuthGameMode<AAnanseGameMode>())
					{
						UE_LOG(LogAnanse, Log, TEXT("The river takes Ananse (stuck in the water)"));
						GM->HandleAnanseDeath(Ananse, true);
					}
					continue;
				}
			}
			FHitResult Hit;
			Actor->AddActorWorldOffset(Drift, true, &Hit);
			if (Hit.bBlockingHit && Hit.ImpactNormal.Z < 0.7f)
			{
				// Wedged against the bank or under the bridge: the water still carries you on (never stuck)
				Actor->AddActorWorldOffset(Drift * (1.f - Hit.Time), false, nullptr, ETeleportType::TeleportPhysics);
			}
		}
	}
}
