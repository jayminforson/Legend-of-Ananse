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

	// The player goes back to a start point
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
