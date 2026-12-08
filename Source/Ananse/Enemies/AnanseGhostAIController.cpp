// Legend of Ananse

#include "AnanseGhostAIController.h"
#include "AnanseHungryGhost.h"
#include "AnanseEnemyBase.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"

AAnanseGhostAIController::AAnanseGhostAIController()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickInterval = 0.f;
}

void AAnanseGhostAIController::SetAIPaused(bool bPaused)
{
	bAIPaused = bPaused;
	if (APawn* P = GetPawn())
	{
		if (UCharacterMovementComponent* Move = P->FindComponentByClass<UCharacterMovementComponent>())
		{
			Move->StopMovementImmediately();
		}
	}
}

void AAnanseGhostAIController::SetAllGhostsPaused(UWorld* World, bool bPaused)
{
	for (TActorIterator<AAnanseGhostAIController> It(World); It; ++It)
	{
		It->SetAIPaused(bPaused);
	}
}

void AAnanseGhostAIController::MoveTowards(AAnanseHungryGhost* Ghost, const FVector& Location)
{
	FVector Dir = Location - Ghost->GetActorLocation();
	Dir.Z = 0.f;
	if (Dir.SizeSquared() > 25.f * 25.f)
	{
		Ghost->AddMovementInput(Dir.GetSafeNormal(), 1.f);
	}
}

void AAnanseGhostAIController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AAnanseHungryGhost* Ghost = Cast<AAnanseHungryGhost>(GetPawn());
	if (!Ghost || Ghost->IsDefeated() || bAIPaused)
	{
		return;
	}
	StateTime += DeltaSeconds;

	auto Enter = [this, Ghost](EAnanseGhostState S)
	{
		if (Ghost->GetGhostState() != S)
		{
			Ghost->SetGhostState(S);
			StateTime = 0.f;
		}
	};

	// Anything that takes control away: pinned, staggered, held as a shield, thrown, broken, airborne
	const bool bStunned = Ghost->IsImmobilised() || Ghost->IsHeldAsShield() || Ghost->IsBeingThrown()
		|| Ghost->IsOpenToTwist() || Ghost->GetCharacterMovement()->IsFalling();
	if (bStunned)
	{
		// (a reeling boss may still lash out: it says so through CanAttack)
		if (!Ghost->CanAttack() || Ghost->GetCharacterMovement()->IsFalling())
		{
			Ghost->CancelAttack();
		}
		Enter(EAnanseGhostState::Stunned);
		return;
	}
	if (Ghost->GetGhostState() == EAnanseGhostState::Stunned)
	{
		Enter(Ghost->bAware ? EAnanseGhostState::Chase : EAnanseGhostState::Patrol);
	}

	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	const float Dist = Player ? FVector::Dist2D(Player->GetActorLocation(), Ghost->GetActorLocation()) : TNumericLimits<float>::Max();
	const bool bCanSee = Player && Dist <= Ghost->SightRange && LineOfSightTo(Player);

	if (Ghost->bAware && Dist > Ghost->LoseInterestRange)
	{
		Ghost->bAware = false;
		Enter(EAnanseGhostState::Patrol);
	}

	switch (Ghost->GetGhostState())
	{
	case EAnanseGhostState::Patrol:
	{
		if (bCanSee)
		{
			Ghost->bAware = true;
			Enter(EAnanseGhostState::Noticed);
			break;
		}
		if (Ghost->PatrolOffsets.Num() > 0)
		{
			const FVector Target = Ghost->GetHomeLocation() + Ghost->PatrolOffsets[PatrolIndex % Ghost->PatrolOffsets.Num()];
			if (FVector::Dist2D(Target, Ghost->GetActorLocation()) < 60.f || StateTime > 6.f)
			{
				PatrolIndex++;
				StateTime = 0.f;
			}
			MoveTowards(Ghost, Target);
		}
		break;
	}
	case EAnanseGhostState::Noticed:
	{
		// Turn to look, then go
		if (Player)
		{
			FVector To = Player->GetActorLocation() - Ghost->GetActorLocation();
			To.Z = 0.f;
			Ghost->SetActorRotation(FMath::RInterpTo(Ghost->GetActorRotation(), To.Rotation(), DeltaSeconds, 8.f));
		}
		if (StateTime >= Ghost->NoticeTime)
		{
			Enter(EAnanseGhostState::Chase);
		}
		break;
	}
	case EAnanseGhostState::Chase:
	{
		if (!Player)
		{
			Enter(EAnanseGhostState::Patrol);
			break;
		}
		// Only a couple of enemies attack at once; the rest hang back at a fair distance
		int32 Attacking = 0;
		for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
		{
			if (*It != Ghost && It->IsAttacking() && FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation()) < 1500.f)
			{
				++Attacking;
			}
		}
		const bool bMayAttack = Attacking < 2;
		if (bMayAttack && Dist <= Ghost->AttackStartRange && Ghost->PerformAttack())
		{
			Enter(EAnanseGhostState::Attack);
			break;
		}
		if (!bMayAttack && Dist < 400.f)
		{
			// Wait your turn: back off a little and circle
			FVector Away = Ghost->GetActorLocation() - Player->GetActorLocation();
			Away.Z = 0.f;
			const FVector Side = FVector::CrossProduct(Away.GetSafeNormal(), FVector::UpVector);
			Ghost->AddMovementInput((Away.GetSafeNormal() * 0.6f + Side * 0.8f).GetSafeNormal(), 0.6f);
			break;
		}
		MoveTowards(Ghost, Player->GetActorLocation());
		break;
	}
	case EAnanseGhostState::Attack:
	{
		if (!Ghost->IsAttacking())
		{
			Enter(EAnanseGhostState::Recover);
		}
		break;
	}
	case EAnanseGhostState::Recover:
	{
		if (StateTime >= Ghost->RecoverTime)
		{
			Enter(Ghost->bAware ? EAnanseGhostState::Chase : EAnanseGhostState::Patrol);
		}
		break;
	}
	default:
		break;
	}
}
