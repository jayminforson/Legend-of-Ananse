// Legend of Ananse

#include "AnanseSilkPullComponent.h"
#include "AnanseSilkAnchor.h"
#include "AnanseSilkLever.h"
#include "AnansePalmBranch.h"
#include "AnanseEnemyBase.h"
#include "AnanseLockOnComponent.h"
#include "AnanseLockOnTarget.h"
#include "AnanseStaffComponent.h"
#include "AnanseGameplayEffects.h"
#include "AnanseComposureTuning.h"
#include "AnanseGameplayTags.h"
#include "HAL/IConsoleManager.h"
#include "AbilitySystemComponent.h"
#include "Ananse.h"
#include "AbilitySystemGlobals.h"
#include "CableComponent.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"

UAnanseSilkPullComponent::UAnanseSilkPullComponent()
{
	PrimaryComponentTick.bCanEverTick = true;
	PrimaryComponentTick.bStartWithTickEnabled = false;
	PrimaryComponentTick.TickGroup = TG_PrePhysics;
}

void UAnanseSilkPullComponent::BeginPlay()
{
	Super::BeginPlay();

	AActor* Owner = GetOwner();
	if (!Owner)
	{
		return;
	}

	// Runtime-created silk line, attached to the owner's root and driven in world space
	SilkLine = NewObject<UCableComponent>(Owner, TEXT("SilkPullLine"));
	SilkLine->SetupAttachment(Owner->GetRootComponent());
	SilkLine->CableWidth = 1.2f;
	SilkLine->NumSegments = 12;
	SilkLine->NumSides = 4;
	SilkLine->SolverIterations = 2;
	SilkLine->CableGravityScale = 0.f;
	SilkLine->bEnableStiffness = true;
	SilkLine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	SilkLine->RegisterComponent();
	SilkLine->SetVisibility(false);
}

FVector UAnanseSilkPullComponent::GetHandLocation() const
{
	if (const UAnanseStaffComponent* Staff = GetOwner() ? GetOwner()->FindComponentByClass<UAnanseStaffComponent>() : nullptr)
	{
		return Staff->GetHandLocation();
	}
	return GetOwner() ? GetOwner()->GetActorLocation() : FVector::ZeroVector;
}

bool UAnanseSilkPullComponent::HasLineOfSight(const AActor* Target, const FVector& To) const
{
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseSilkLOS), false, GetOwner());
	Params.AddIgnoredActor(Target);
	FHitResult Hit;
	if (!GetWorld()->LineTraceSingleByChannel(Hit, GetHandLocation(), To, ECC_Visibility, Params))
	{
		return true;
	}
	// Also fine if the camera can see it (Ananse's body or a ledge edge can hide it from the hand)
	if (const APawn* Pawn = Cast<APawn>(GetOwner()))
	{
		if (AController* Controller = Pawn->GetController())
		{
			FVector ViewLocation;
			FRotator ViewRotation;
			Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
			return !GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, To, ECC_Visibility, Params);
		}
	}
	return false;
}

static TAutoConsoleVariable<int32> CVarAnanseDebugSilk(TEXT("Ananse.DebugSilk"), 0, TEXT("1 = log why each silk anchor is or isn't a target"));

AAnanseSilkAnchor* UAnanseSilkPullComponent::FindAnchorInAim() const
{
	const bool bDebug = CVarAnanseDebugSilk.GetValueOnGameThread() > 0;
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}

	FVector ViewLocation = Pawn->GetActorLocation();
	FRotator ViewRotation = Pawn->GetActorRotation();
	if (AController* Controller = Pawn->GetController())
	{
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	const FVector ViewDir = ViewRotation.Vector();
	const float CosHalf = FMath::Cos(FMath::DegreesToRadians(AnchorAimHalfAngle));

	AAnanseSilkAnchor* Best = nullptr;
	float BestDot = -1.f;
	for (TActorIterator<AAnanseSilkAnchor> It(GetWorld()); It; ++It)
	{
		AAnanseSilkAnchor* Anchor = *It;
		if (!IAnanseLockOnTarget::Execute_CanBeLockedOn(Anchor))
		{
			continue;
		}
		const FVector Loc = IAnanseLockOnTarget::Execute_GetLockOnLocation(Anchor);
		if (FVector::Dist(Pawn->GetActorLocation(), Loc) > AnchorRange)
		{
			continue;
		}
		const float Dot = FVector::DotProduct(ViewDir, (Loc - ViewLocation).GetSafeNormal());
		if (bDebug)
		{
			FHitResult Hit;
			FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseSilkDebug), false, GetOwner());
			Params.AddIgnoredActor(Anchor);
			const bool bBlocked = GetWorld()->LineTraceSingleByChannel(Hit, GetHandLocation(), Loc, ECC_Visibility, Params);
			UE_LOG(LogAnanse, Display, TEXT("SILKDEBUG %s angle %.1f (max %.1f) dist %.0f blocked by %s/%s view %s"), *Anchor->GetName(),
				FMath::RadiansToDegrees(FMath::Acos(FMath::Clamp(Dot, -1.f, 1.f))), AnchorAimHalfAngle, FVector::Dist(Pawn->GetActorLocation(), Loc),
				bBlocked ? *GetNameSafe(Hit.GetActor()) : TEXT("-"), bBlocked ? *GetNameSafe(Hit.GetComponent()) : TEXT("-"), *ViewRotation.ToCompactString());
		}
		if (Dot >= CosHalf && Dot > BestDot && HasLineOfSight(Anchor, Loc))
		{
			BestDot = Dot;
			Best = Anchor;
		}
	}
	return Best;
}

EAnanseSilkPullResult UAnanseSilkPullComponent::SilkPull()
{
	if (bZipping || !GetOwner())
	{
		return EAnanseSilkPullResult::None;
	}

	EAnanseSilkPullResult Result = EAnanseSilkPullResult::None;
	AActor* Target = nullptr;

	const UAnanseLockOnComponent* LockOn = GetOwner()->FindComponentByClass<UAnanseLockOnComponent>();
	AAnanseEnemyBase* Threaded = FindThreadedEnemy();
	AAnanseEnemyBase* LockedEnemy = LockOn ? Cast<AAnanseEnemyBase>(LockOn->GetLockedTarget()) : nullptr;

	// A thread from a perfect slip makes the pull free: no lock needed, long range
	if (Threaded && (!LockOn || !LockOn->IsLockedOn() || LockedEnemy == Threaded))
	{
		Target = Threaded;
		Result = YankEnemy(Threaded, true) ? EAnanseSilkPullResult::YankEnemy : EAnanseSilkPullResult::None;
	}
	else if (LockOn && LockOn->IsLockedOn())
	{
		Target = LockOn->GetLockedTarget();
		if (AAnanseSilkAnchor* Anchor = Cast<AAnanseSilkAnchor>(Target))
		{
			Result = StartZip(Anchor) ? EAnanseSilkPullResult::Zip : EAnanseSilkPullResult::None;
		}
		else if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Target))
		{
			Result = YankEnemy(Enemy) ? EAnanseSilkPullResult::YankEnemy : EAnanseSilkPullResult::None;
		}
		else if (AAnansePalmBranch* Branch = Cast<AAnansePalmBranch>(Target))
		{
			// A tug on the palm branch: the taunt of the Onini story
			ShowLine(Branch, LineShowTime);
			Branch->Provoke(GetOwner());
			Result = EAnanseSilkPullResult::PullLever;
		}
		else if (AAnanseSilkLever* Lever = Cast<AAnanseSilkLever>(Target))
		{
			Result = PullLever(Lever) ? EAnanseSilkPullResult::PullLever : EAnanseSilkPullResult::None;
		}
	}
	else if (AAnanseSilkAnchor* Anchor = FindAnchorInAim())
	{
		Target = Anchor;
		Result = StartZip(Anchor) ? EAnanseSilkPullResult::Zip : EAnanseSilkPullResult::None;
	}
	else
	{
		// Forgiving fallbacks: a lever close by, else the nearest visible anchor we're not already standing at
		AAnanseSilkLever* NearLever = nullptr;
		AAnanseSilkAnchor* NearAnchor = nullptr;
		float LeverDist = NearbyLeverRange, AnchorDist = NearbyAnchorRange;
		const FVector Here = GetOwner()->GetActorLocation();
		for (TActorIterator<AActor> It(GetWorld()); It; ++It)
		{
			if (AAnanseSilkLever* L = Cast<AAnanseSilkLever>(*It))
			{
				const float D = FVector::Dist(Here, L->GetActorLocation());
				if (!L->IsPulled() && D < LeverDist && HasLineOfSight(L, IAnanseLockOnTarget::Execute_GetLockOnLocation(L)))
				{
					LeverDist = D;
					NearLever = L;
				}
			}
			else if (AAnanseSilkAnchor* A = Cast<AAnanseSilkAnchor>(*It))
			{
				const FVector Loc = IAnanseLockOnTarget::Execute_GetLockOnLocation(A);
				const float D = FVector::Dist(Here, Loc);
				if (IAnanseLockOnTarget::Execute_CanBeLockedOn(A) && D < AnchorDist && FVector::Dist2D(Here, A->GetLandingLocation()) > 250.f && HasLineOfSight(A, Loc))
				{
					AnchorDist = D;
					NearAnchor = A;
				}
			}
		}
		if (NearLever)
		{
			Target = NearLever;
			Result = PullLever(NearLever) ? EAnanseSilkPullResult::PullLever : EAnanseSilkPullResult::None;
		}
		else if (NearAnchor)
		{
			Target = NearAnchor;
			Result = StartZip(NearAnchor) ? EAnanseSilkPullResult::Zip : EAnanseSilkPullResult::None;
		}
	}

	if (Result != EAnanseSilkPullResult::None)
	{
		OnSilkPull.Broadcast(Result, Target);
	}
	return Result;
}

bool UAnanseSilkPullComponent::StartZip(AAnanseSilkAnchor* Anchor)
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	if (!Character || !Anchor)
	{
		return false;
	}

	const float HalfHeight = Character->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
	ZipStart = Character->GetActorLocation();
	ZipEnd = Anchor->GetLandingLocation() + FVector(0.f, 0.f, HalfHeight + 2.f);
	ZipDuration = FMath::Clamp(FVector::Dist(ZipStart, ZipEnd) / FMath::Max(ZipSpeed, 1.f), 0.25f, 2.f);
	ZipElapsed = 0.f;
	ZipAnchor = Anchor;
	bZipping = true;

	// Authored path: no physics, no input, collision ignored until landing
	UCharacterMovementComponent* Move = Character->GetCharacterMovement();
	Move->StopMovementImmediately();
	Move->DisableMovement();
	if (AController* Controller = Character->GetController())
	{
		Controller->SetIgnoreMoveInput(true);
	}

	ShowLine(Anchor, ZipDuration);
	SetComponentTickEnabled(true);

	// The lock has done its job
	if (UAnanseLockOnComponent* LockOn = Character->FindComponentByClass<UAnanseLockOnComponent>())
	{
		if (LockOn->GetLockedTarget() == Anchor)
		{
			LockOn->ClearLockOn();
		}
	}

	UE_LOG(LogAnanse, Log, TEXT("Silk zip to %s (%.0f cm, %.2f s)"), *Anchor->GetName(), FVector::Dist(ZipStart, ZipEnd), ZipDuration);
	return true;
}

void UAnanseSilkPullComponent::FinishZip()
{
	ACharacter* Character = Cast<ACharacter>(GetOwner());
	bZipping = false;
	if (Character)
	{
		Character->SetActorLocation(ZipEnd, false, nullptr, ETeleportType::TeleportPhysics);
		Character->GetCharacterMovement()->SetMovementMode(MOVE_Falling);
		if (AController* Controller = Character->GetController())
		{
			Controller->SetIgnoreMoveInput(false);
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("Silk zip landed at %s"), *ZipEnd.ToCompactString());
	OnZipFinished.Broadcast(EAnanseSilkPullResult::Zip, ZipAnchor.Get());
	ZipAnchor.Reset();
}

AAnanseEnemyBase* UAnanseSilkPullComponent::FindThreadedEnemy() const
{
	const AActor* Owner = GetOwner();
	AAnanseEnemyBase* Best = nullptr;
	float BestDist = ThreadedRange;
	for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
	{
		const UAbilitySystemComponent* ASC = It->GetAbilitySystemComponent();
		if (It->IsDefeated() || !ASC || !ASC->HasMatchingGameplayTag(AnanseGameplayTags::State_Threaded))
		{
			continue;
		}
		const float Dist = FVector::Dist(Owner->GetActorLocation(), It->GetActorLocation());
		if (Dist <= BestDist)
		{
			BestDist = Dist;
			Best = *It;
		}
	}
	return Best;
}

bool UAnanseSilkPullComponent::YankEnemy(AAnanseEnemyBase* Enemy, bool bFree)
{
	AActor* Owner = GetOwner();
	if (!Enemy || Enemy->IsDefeated())
	{
		return false;
	}

	FVector ToOwner = Owner->GetActorLocation() - Enemy->GetActorLocation();
	ToOwner.Z = 0.f;
	const float Distance = ToOwner.Size();
	if ((!bFree && Distance > YankRange) || Distance <= YankStopDistance)
	{
		return false;
	}

	if (bFree)
	{
		// The thread is used up
		AnanseEffects::RemoveTimedTag(Enemy->GetAbilitySystemComponent(), AnanseGameplayTags::State_Threaded);
	}

	// Travel a fixed distance towards Ananse, never closer than YankStopDistance.
	// A short hop: airborne time comes from YankLift, so the enemy can sail off a ledge.
	const float Travel = FMath::Min(YankDistance, Distance - YankStopDistance);
	const float Gravity = FMath::Abs(Enemy->GetCharacterMovement()->GetGravityZ());
	const float AirTime = (2.f * YankLift) / FMath::Max(Gravity, 1.f);
	const FVector Horizontal = ToOwner.GetSafeNormal() * (Travel / FMath::Max(AirTime, 0.05f));

	Enemy->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
	Enemy->LaunchCharacter(Horizontal + FVector(0.f, 0.f, YankLift), true, true);

	if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Enemy))
	{
		AnanseEffects::ApplyComposureDamage(UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Owner), TargetASC, UAnanseComposureTuning::Get(this).SilkYank);
	}

	ShowLine(Enemy, FMath::Min(AirTime, LineShowTime * 2.f));
	UE_LOG(LogAnanse, Log, TEXT("Silk yank %s %.0f cm towards %s%s"), *Enemy->GetName(), Travel, *Owner->GetName(), bFree ? TEXT(" (free: threaded)") : TEXT(""));
	return true;
}

bool UAnanseSilkPullComponent::PullLever(AAnanseSilkLever* Lever)
{
	if (!Lever || FVector::Dist(GetOwner()->GetActorLocation(), Lever->GetActorLocation()) > LeverRange)
	{
		return false;
	}
	ShowLine(Lever, LineShowTime);
	const bool bPulled = Lever->Pull(GetOwner());
	if (bPulled)
	{
		if (UAnanseLockOnComponent* LockOn = GetOwner()->FindComponentByClass<UAnanseLockOnComponent>())
		{
			LockOn->ClearLockOn();
		}
	}
	return bPulled;
}

void UAnanseSilkPullComponent::ShowLine(AActor* Target, float Duration)
{
	if (!SilkLine || !Target)
	{
		return;
	}
	LineTarget = Target;
	LineTimeLeft = Duration;
	SilkLine->SetVisibility(true);
	SetComponentTickEnabled(true);
}

void UAnanseSilkPullComponent::HideLine()
{
	LineTarget.Reset();
	LineTimeLeft = 0.f;
	if (SilkLine)
	{
		SilkLine->SetVisibility(false);
	}
}

void UAnanseSilkPullComponent::TickComponent(float DeltaTime, ELevelTick TickType, FActorComponentTickFunction* ThisTickFunction)
{
	Super::TickComponent(DeltaTime, TickType, ThisTickFunction);

	AActor* Owner = GetOwner();

	if (bZipping && Owner)
	{
		ZipElapsed += DeltaTime;
		const float Alpha = FMath::Clamp(ZipElapsed / ZipDuration, 0.f, 1.f);
		const float Eased = FMath::InterpEaseInOut(0.f, 1.f, Alpha, 1.6f);
		const float Arc = FMath::Sin(Alpha * PI) * FVector::Dist(ZipStart, ZipEnd) * ZipArc;
		Owner->SetActorLocation(FMath::Lerp(ZipStart, ZipEnd, Eased) + FVector(0.f, 0.f, Arc), false, nullptr, ETeleportType::TeleportPhysics);

		FVector Facing = ZipEnd - ZipStart;
		Facing.Z = 0.f;
		if (!Facing.IsNearlyZero())
		{
			Owner->SetActorRotation(Facing.Rotation());
		}

		if (Alpha >= 1.f)
		{
			FinishZip();
			HideLine();
		}
	}

	// Silk line from hand to target
	if (AActor* Target = LineTarget.Get())
	{
		LineTimeLeft -= DeltaTime;
		const FVector To = Target->Implements<UAnanseLockOnTarget>() ? IAnanseLockOnTarget::Execute_GetLockOnLocation(Target) : Target->GetActorLocation();
		USceneComponent* OwnerRoot = Owner->GetRootComponent();
		SilkLine->SetWorldLocation(GetHandLocation());
		SilkLine->SetAttachEndToComponent(OwnerRoot);
		SilkLine->EndLocation = OwnerRoot->GetComponentTransform().InverseTransformPosition(To);
		SilkLine->CableLength = FMath::Max(FVector::Dist(GetHandLocation(), To) * 0.98f, 10.f);
		if (LineTimeLeft <= 0.f && !bZipping)
		{
			HideLine();
		}
	}
	else if (SilkLine && SilkLine->IsVisible())
	{
		HideLine();
	}

	if (!bZipping && !LineTarget.IsValid())
	{
		SetComponentTickEnabled(false);
	}
}
