// Legend of Ananse

#include "AnanseGhostAIController.h"
#include "AnanseHungryGhost.h"
#include "AnanseNoise.h"
#include "AnanseExplosivePot.h"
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

void AAnanseGhostAIController::FaceTowards(AAnanseHungryGhost* Ghost, const FVector& Location, float DeltaSeconds)
{
	FVector To = Location - Ghost->GetActorLocation();
	To.Z = 0.f;
	if (!To.IsNearlyZero())
	{
		Ghost->SetActorRotation(FMath::RInterpTo(Ghost->GetActorRotation(), To.Rotation(), DeltaSeconds, 6.f));
	}
}

void AAnanseGhostAIController::SteerTowards(AAnanseHungryGhost* Ghost, const FVector& Location, float Scale)
{
	// Towards the goal, away from other enemies close by (spacing) and from live pots (hazards)
	FVector Dir = Location - Ghost->GetActorLocation();
	Dir.Z = 0.f;
	Dir = Dir.GetSafeNormal();
	FVector Push = FVector::ZeroVector;
	for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
	{
		if (*It == Ghost || It->IsDefeated()) { continue; }
		FVector Away = Ghost->GetActorLocation() - It->GetActorLocation();
		Away.Z = 0.f;
		const float D = Away.Size();
		if (D < 200.f && D > 1.f) { Push += Away / D * (1.f - D / 200.f); }
	}
	for (TActorIterator<AAnanseExplosivePot> It(GetWorld()); It; ++It)
	{
		if (It->HasExploded()) { continue; }
		FVector Away = Ghost->GetActorLocation() - It->GetActorLocation();
		Away.Z = 0.f;
		const float D = Away.Size();
		if (D < 260.f && D > 1.f) { Push += Away / D * (1.f - D / 260.f) * 1.5f; }
	}
	const FVector Move = (Dir + Push).GetSafeNormal();
	if (!Move.IsNearlyZero())
	{
		Ghost->AddMovementInput(Move, Scale);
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
	Ghost->UpdateBossBreakFree(DeltaSeconds);
	if (FlankSlot < 0) { FlankSlot = (int32)(Ghost->GetUniqueID() % 7); }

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
	// Sight: a cone in front (it turns to look), plus a short all-round sense; walls block it
	bool bInCone = false;
	if (Player)
	{
		FVector To = Player->GetActorLocation() - Ghost->GetActorLocation();
		To.Z = 0.f;
		bInCone = Dist <= Ghost->ProximitySense || FVector::DotProduct(To.GetSafeNormal(), Ghost->GetActorForwardVector()) >= FMath::Cos(FMath::DegreesToRadians(Ghost->SightHalfAngle));
	}
	const bool bCanSee = Player && Dist <= Ghost->SightRange && (bInCone || Ghost->bAware) && LineOfSightTo(Player);
	if (bCanSee)
	{
		Ghost->LastKnownPlayerLocation = Player->GetActorLocation();
		LastSeenTime = GetWorld()->GetTimeSeconds();
	}

	// Memory: out of sight for a while, it goes to search where Ananse was last seen
	if (Ghost->bAware && !bCanSee && GetWorld()->GetTimeSeconds() - LastSeenTime > 2.5f
		&& (Ghost->GetGhostState() == EAnanseGhostState::Chase || Ghost->GetGhostState() == EAnanseGhostState::Recover))
	{
		Enter(EAnanseGhostState::Search);
	}
	if (Ghost->bAware && Dist > Ghost->LoseInterestRange)
	{
		Ghost->bAware = false;
		Enter(EAnanseGhostState::Patrol);
	}

	// Hearing: a strike, a throw, a pot going off - unaware ghosts go and look
	if (!Ghost->bAware && (Ghost->GetGhostState() == EAnanseGhostState::Patrol || Ghost->GetGhostState() == EAnanseGhostState::Investigate))
	{
		FVector Heard;
		if (AnanseNoise::Heard(this, Ghost->GetActorLocation(), LastHeardTime, Heard))
		{
			LastHeardTime = GetWorld()->GetTimeSeconds();
			NoiseLocation = Heard;
			Enter(EAnanseGhostState::Investigate);
		}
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
			if (*It != Ghost && !It->bIsBoss && It->IsAttacking() && FVector::Dist2D(It->GetActorLocation(), Player->GetActorLocation()) < 1500.f)
			{
				++Attacking;
			}
		}
		const bool bMayAttack = Attacking < 2 || Ghost->bIsBoss; // a boss never waits for his brood
		if (bMayAttack && Dist <= Ghost->AttackStartRange && Ghost->PerformAttack())
		{
			Enter(EAnanseGhostState::Attack);
			break;
		}
		if (!bMayAttack)
		{
			// Wait your turn: hold a flanking slot round Ananse at a fair distance, keeping apart from the others
			const float SlotAngle = FMath::DegreesToRadians(45.f + 70.f * (FlankSlot % 5)) * (FlankSlot % 2 ? 1.f : -1.f);
			FVector Back = Ghost->GetActorLocation() - Player->GetActorLocation();
			Back.Z = 0.f;
			const FVector Facing = Player->GetActorForwardVector().GetSafeNormal2D();
			const FVector SlotDir = Facing.RotateAngleAxis(FMath::RadiansToDegrees(SlotAngle), FVector::UpVector);
			const FVector Slot = Player->GetActorLocation() + SlotDir * 480.f;
			FaceTowards(Ghost, Player->GetActorLocation(), DeltaSeconds);
			if (FVector::Dist2D(Slot, Ghost->GetActorLocation()) > 80.f)
			{
				SteerTowards(Ghost, Slot, 0.65f);
			}
			break;
		}
		SteerTowards(Ghost, Player->GetActorLocation(), 1.f);
		break;
	}
	case EAnanseGhostState::Investigate:
	{
		if (bCanSee) { Ghost->bAware = true; Enter(EAnanseGhostState::Noticed); break; }
		FaceTowards(Ghost, NoiseLocation, DeltaSeconds);
		if (FVector::Dist2D(NoiseLocation, Ghost->GetActorLocation()) > 120.f && StateTime < 6.f) { MoveTowards(Ghost, NoiseLocation); }
		else if (StateTime > 8.f) { Enter(EAnanseGhostState::Patrol); }
		break;
	}
	case EAnanseGhostState::Search:
	{
		if (bCanSee) { Enter(EAnanseGhostState::Chase); break; }
		if (FVector::Dist2D(Ghost->LastKnownPlayerLocation, Ghost->GetActorLocation()) > 120.f && StateTime < 6.f)
		{
			MoveTowards(Ghost, Ghost->LastKnownPlayerLocation);
		}
		else
		{
			// Look around where it lost him
			Ghost->AddActorWorldRotation(FRotator(0.f, 90.f * DeltaSeconds, 0.f));
			if (StateTime > 9.f) { Ghost->bAware = false; Enter(EAnanseGhostState::Patrol); }
		}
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
