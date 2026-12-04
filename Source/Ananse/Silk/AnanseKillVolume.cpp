// Legend of Ananse

#include "AnanseKillVolume.h"
#include "AnanseEnemyBase.h"
#include "Ananse.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "GameFramework/GameModeBase.h"
#include "AnanseGameMode.h"
#include "AnanseCharacter.h"

AAnanseKillVolume::AAnanseKillVolume()
{
	Box = CreateDefaultSubobject<UBoxComponent>(TEXT("Box"));
	RootComponent = Box;
	Box->SetBoxExtent(FVector(500.f, 500.f, 100.f));
	Box->SetCollisionProfileName(UCollisionProfile::DefaultProjectile_ProfileName);
	Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Box->SetCollisionResponseToAllChannels(ECR_Ignore);
	Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Box->SetGenerateOverlapEvents(true);
	Box->ShapeColor = FColor::Red;
	Box->OnComponentBeginOverlap.AddDynamic(this, &AAnanseKillVolume::HandleOverlap);
}

void AAnanseKillVolume::SetExtent(const FVector& HalfExtent)
{
	Box->SetBoxExtent(HalfExtent);
}

float AAnanseKillVolume::GetTwistHazardDistance(const FVector& Location) const
{
	const FBox Bounds = Box->Bounds.GetBox();
	return FMath::Sqrt(Bounds.ComputeSquaredDistanceToPoint(Location));
}

FVector AAnanseKillVolume::GetTwistThrowPoint(const FVector& From) const
{
	// Nearest point over the volume, pushed a little further in so the enemy clears the edge
	const FBox Bounds = Box->Bounds.GetBox();
	FVector Point(FMath::Clamp(From.X, Bounds.Min.X, Bounds.Max.X), FMath::Clamp(From.Y, Bounds.Min.Y, Bounds.Max.Y), From.Z);
	FVector Inward = Bounds.GetCenter() - Point;
	Inward.Z = 0.f;
	const float Push = FMath::Min(150.f, Inward.Size());
	return Point + Inward.GetSafeNormal() * Push;
}

void AAnanseKillVolume::HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (!HasAuthority() || !OtherActor)
	{
		return;
	}

	if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(OtherActor))
	{
		UE_LOG(LogAnanse, Log, TEXT("%s fell into %s"), *Enemy->GetName(), *GetName());
		Enemy->Defeat();
		return;
	}

	// Ananse: a fall is a death (respawn at the checkpoint)
	if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(OtherActor))
	{
		if (AAnanseGameMode* AnanseMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>())
		{
			AnanseMode->HandleAnanseDeath(Ananse, true);
			return;
		}
	}

	// Other player characters go back to a start point
	if (ACharacter* Character = Cast<ACharacter>(OtherActor))
	{
		AController* Controller = Character->GetController();
		AGameModeBase* GameMode = GetWorld()->GetAuthGameMode();
		if (Controller && Controller->IsPlayerController() && GameMode)
		{
			if (AActor* Start = GameMode->FindPlayerStart(Controller))
			{
				Character->GetCharacterMovement()->StopMovementImmediately();
				Character->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
				UE_LOG(LogAnanse, Log, TEXT("%s fell into %s, returned to start"), *Character->GetName(), *GetName());
			}
		}
	}
}
