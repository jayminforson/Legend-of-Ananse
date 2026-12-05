// Legend of Ananse

#include "AnanseLockOnComponent.h"
#include "AnanseLockOnTarget.h"
#include "EngineUtils.h"
#include "AnanseFeedback.h"
#include "AnanseEnemyBase.h"
#include "Ananse.h"
#include "DrawDebugHelpers.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

UAnanseLockOnComponent::UAnanseLockOnComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PostPhysics;
}

void UAnanseLockOnComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	LockedTarget.Reset();
	Super::EndPlay(EndPlayReason);
}

AController* UAnanseLockOnComponent::GetOwnerController() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	return Pawn ? Pawn->GetController() : nullptr;
}

bool UAnanseLockOnComponent::GetViewPoint(FVector& OutLocation, FRotator& OutRotation) const
{
	if (AController* Controller = GetOwnerController())
	{
		Controller->GetPlayerViewPoint(OutLocation, OutRotation);
		return true;
	}
	if (const AActor* Owner = GetOwner())
	{
		Owner->GetActorEyesViewPoint(OutLocation, OutRotation);
		return true;
	}
	return false;
}

bool UAnanseLockOnComponent::IsValidTarget(const AActor* Actor)
{
	return IsValid(Actor)
		&& Actor->Implements<UAnanseLockOnTarget>()
		&& !Actor->IsHidden()
		&& IAnanseLockOnTarget::Execute_CanBeLockedOn(Actor);
}

FVector UAnanseLockOnComponent::GetTargetLocation(const AActor* Actor)
{
	return IAnanseLockOnTarget::Execute_GetLockOnLocation(Actor);
}

FVector UAnanseLockOnComponent::GetLockedTargetLocation() const
{
	const AActor* Target = LockedTarget.Get();
	return Target ? GetTargetLocation(Target) : FVector::ZeroVector;
}

bool UAnanseLockOnComponent::HasLineOfSight(const AActor* Target, const FVector& TargetLocation) const
{
	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetViewPoint(ViewLocation, ViewRotation))
	{
		return false;
	}

	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseLockOnLOS), false, GetOwner());
	Params.AddIgnoredActor(Target);

	FHitResult Hit;
	const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, TargetLocation, LineOfSightChannel, Params);
	return !bBlocked;
}

void UAnanseLockOnComponent::GatherCandidates(TArray<FCandidate>& OutCandidates, bool bRequireCone) const
{
	OutCandidates.Reset();

	FVector ViewLocation;
	FRotator ViewRotation;
	const AActor* Owner = GetOwner();
	if (!Owner || !GetViewPoint(ViewLocation, ViewRotation))
	{
		return;
	}

	const FVector ViewDir = ViewRotation.Vector();
	const FVector OwnerLocation = Owner->GetActorLocation();
	const float CosHalfAngle = FMath::Cos(FMath::DegreesToRadians(AcquireConeHalfAngle));

	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (Actor == Owner || !IsValidTarget(Actor))
		{
			continue;
		}

		const FVector Location = GetTargetLocation(Actor);
		const float Distance = FVector::Dist(OwnerLocation, Location);
		if (Distance > AcquireDistance)
		{
			continue;
		}

		const FVector ToTarget = (Location - ViewLocation).GetSafeNormal();
		const float Dot = FVector::DotProduct(ViewDir, ToTarget);
		if (bRequireCone && Dot < CosHalfAngle)
		{
			continue;
		}

		if (!HasLineOfSight(Actor, Location))
		{
			continue;
		}

		const float AngleDeg = FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f)));
		const float AngleNorm = AngleDeg / FMath::Max(AcquireConeHalfAngle, 1.f);
		const float DistNorm = Distance / FMath::Max(AcquireDistance, 1.f);

		FCandidate& C = OutCandidates.AddDefaulted_GetRef();
		C.Actor = Actor;
		C.Location = Location;
		C.Score = AngleWeight * AngleNorm + (1.f - AngleWeight) * DistNorm; // lower is better
		if (Cast<AAnanseEnemyBase>(Actor))
		{
			C.Score -= 0.35f; // players lock on to enemies far more than to objects
		}
	}
}

bool UAnanseLockOnComponent::TryLockOn()
{
	TArray<FCandidate> Candidates;
	GatherCandidates(Candidates, true);

	const FCandidate* Best = nullptr;
	for (const FCandidate& C : Candidates)
	{
		if (!Best || C.Score < Best->Score)
		{
			Best = &C;
		}
	}

	if (!Best)
	{
		// Nothing in view: the nearest visible enemy anywhere around (the camera will turn to it)
		TArray<FCandidate> All;
		GatherCandidates(All, false);
		for (const FCandidate& C : All)
		{
			if (Cast<AAnanseEnemyBase>(C.Actor) && (!Best || C.Score < Best->Score))
			{
				Best = &C;
			}
		}
		if (Best)
		{
			SetTarget(Best->Actor);
			return true;
		}
	}
	if (Best)
	{
		SetTarget(Best->Actor);
		return true;
	}
	UE_LOG(LogAnanse, Log, TEXT("Lock-on: nothing to lock on to"));
	return false;
}

void UAnanseLockOnComponent::ToggleLockOn()
{
	if (IsLockedOn())
	{
		ClearLockOn();
	}
	else
	{
		TryLockOn();
	}
}

void UAnanseLockOnComponent::ClearLockOn()
{
	SetTarget(nullptr);
}

bool UAnanseLockOnComponent::LockOnTo(AActor* Target)
{
	if (!IsValidTarget(Target))
	{
		return false;
	}
	SetTarget(Target);
	return true;
}

bool UAnanseLockOnComponent::SwitchTarget(float Direction)
{
	AActor* Current = LockedTarget.Get();
	if (!Current || FMath::IsNearlyZero(Direction))
	{
		return false;
	}

	FVector ViewLocation;
	FRotator ViewRotation;
	if (!GetViewPoint(ViewLocation, ViewRotation))
	{
		return false;
	}

	// Anything in range and in sight can be switched to, not just the cone in front
	TArray<FCandidate> Candidates;
	GatherCandidates(Candidates, false);

	const float CurrentYaw = (GetTargetLocation(Current) - ViewLocation).Rotation().Yaw;
	const float Sign = Direction > 0.f ? 1.f : -1.f;

	const FCandidate* Best = nullptr;
	float BestDelta = TNumericLimits<float>::Max();
	for (const FCandidate& C : Candidates)
	{
		if (C.Actor == Current)
		{
			continue;
		}
		// Positive delta = to the right of the current target from the camera's view
		const float Delta = FRotator::NormalizeAxis((C.Location - ViewLocation).Rotation().Yaw - CurrentYaw) * Sign;
		if (Delta > 0.f && Delta < BestDelta)
		{
			BestDelta = Delta;
			Best = &C;
		}
	}

	if (Best)
	{
		SetTarget(Best->Actor);
		return true;
	}
	return false;
}

void UAnanseLockOnComponent::SetTarget(AActor* NewTarget)
{
	AActor* OldTarget = LockedTarget.Get();
	if (OldTarget == NewTarget)
	{
		return;
	}

	LockedTarget = NewTarget;
	TimeOutOfSight = 0.f;
	UE_LOG(LogAnanse, Log, TEXT("Lock-on: %s"), NewTarget ? *NewTarget->GetName() : TEXT("released"));
	if (NewTarget)
	{
		AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::LockOn, 0.6f);
	}
	SetComponentTickEnabled(NewTarget != nullptr);
	OnTargetChanged.Broadcast(NewTarget, OldTarget);
}

void UAnanseLockOnComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Target = LockedTarget.Get();
	const AActor* Owner = GetOwner();
	if (!Owner || !IsValidTarget(Target))
	{
		ClearLockOn();
		return;
	}

	const FVector TargetLocation = GetTargetLocation(Target);

	// Break on distance
	if (FVector::Dist(Owner->GetActorLocation(), TargetLocation) > BreakDistance)
	{
		ClearLockOn();
		return;
	}

	// Break on sustained loss of sight
	if (HasLineOfSight(Target, TargetLocation))
	{
		TimeOutOfSight = 0.f;
	}
	else
	{
		TimeOutOfSight += DeltaTime;
		if (TimeOutOfSight > LineOfSightGraceTime)
		{
			ClearLockOn();
			return;
		}
	}

	// Steer the camera towards the target
	AController* Controller = GetOwnerController();
	if (Controller && ControlRotationInterpSpeed > 0.f)
	{
		FVector ViewLocation;
		FRotator ViewRotation;
		GetViewPoint(ViewLocation, ViewRotation);

		FRotator Desired = (TargetLocation - Owner->GetActorLocation()).Rotation();
		Desired.Pitch = FMath::Clamp(Desired.Pitch + PitchOffset, -60.f, 40.f);
		Desired.Roll = 0.f;

		const FRotator Current = Controller->GetControlRotation();
		Controller->SetControlRotation(FMath::RInterpTo(Current, Desired, DeltaTime, ControlRotationInterpSpeed));
	}

#if ENABLE_DRAW_DEBUG
	if (bDrawDebug)
	{
		DrawDebugSphere(GetWorld(), TargetLocation, 30.f, 12, FColor::Orange, false, 0.f);
	}
#endif
}

#if !UE_BUILD_SHIPPING
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

// Ananse.LockOnDebug: logs every lock-on candidate and why it would be accepted or rejected
static FAutoConsoleCommandWithWorld GAnanseLockOnDebugCommand(
	TEXT("Ananse.LockOnDebug"),
	TEXT("Log every lock-on candidate with distance, angle and line of sight."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		APawn* Pawn = UGameplayStatics::GetPlayerPawn(World, 0);
		UAnanseLockOnComponent* LockOn = Pawn ? Pawn->FindComponentByClass<UAnanseLockOnComponent>() : nullptr;
		if (!LockOn)
		{
			UE_LOG(LogTemp, Display, TEXT("LOCKONDEBUG no player lock-on component"));
			return;
		}
		FVector ViewLocation;
		FRotator ViewRotation;
		Pawn->GetController()->GetPlayerViewPoint(ViewLocation, ViewRotation);
		UE_LOG(LogTemp, Display, TEXT("LOCKONDEBUG view %s rot %s pawn %s"), *ViewLocation.ToCompactString(), *ViewRotation.ToCompactString(), *Pawn->GetActorLocation().ToCompactString());
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			if (!It->Implements<UAnanseLockOnTarget>())
			{
				continue;
			}
			const FVector Loc = IAnanseLockOnTarget::Execute_GetLockOnLocation(*It);
			const float Dot = FVector::DotProduct(ViewRotation.Vector(), (Loc - ViewLocation).GetSafeNormal());
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseLockOnDebug), false, Pawn);
			Params.AddIgnoredActor(*It);
			const bool bBlocked = World->LineTraceSingleByChannel(Hit, ViewLocation, Loc, LockOn->LineOfSightChannel, Params);
			UE_LOG(LogTemp, Display, TEXT("LOCKONDEBUG %s lockable=%d dist=%.0f angle=%.1f blockedBy=%s/%s"), *It->GetName(),
				IAnanseLockOnTarget::Execute_CanBeLockedOn(*It) ? 1 : 0, FVector::Dist(Pawn->GetActorLocation(), Loc),
				FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f))),
				bBlocked ? *GetNameSafe(Hit.GetActor()) : TEXT("-"), bBlocked ? *GetNameSafe(Hit.GetComponent()) : TEXT("-"));
		}
	}));
#endif
