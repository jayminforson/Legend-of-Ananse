// Legend of Ananse

#include "AnanseStaffComponent.h"
#include "AnanseArt.h"
#include "GameFramework/Character.h"
#include "AnanseStaffProjectile.h"
#include "AnanseLockOnComponent.h"
#include "AnanseGameplayEffects.h"
#include "AnanseComposureTuning.h"
#include "Ananse.h"
#include "AnanseFeedback.h"
#include "AnanseEnemyBase.h"
#include "AnansePalmBranch.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/World.h"
#include "GameFramework/Character.h"
#include "GameFramework/Controller.h"

UAnanseStaffComponent::UAnanseStaffComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
	StaffClass = AAnanseStaffProjectile::StaticClass();
}

void UAnanseStaffComponent::EndPlay(const EEndPlayReason::Type EndPlayReason)
{
	if (AAnanseStaffProjectile* Staff = ActiveStaff.Get())
	{
		Staff->Destroy();
	}
	ActiveStaff.Reset();
	Super::EndPlay(EndPlayReason);
}

UAbilitySystemComponent* UAnanseStaffComponent::GetOwnerASC() const
{
	return UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(GetOwner());
}

FVector UAnanseStaffComponent::GetHandLocation() const
{
	const AActor* Owner = GetOwner();
	if (!Owner)
	{
		return FVector::ZeroVector;
	}
	if (const ACharacter* Character = Cast<ACharacter>(Owner))
	{
		const USkeletalMeshComponent* Mesh = Character->GetMesh();
		if (Mesh && Mesh->GetSkeletalMeshAsset() && Mesh->DoesSocketExist(HandSocketName))
		{
			return Mesh->GetSocketLocation(HandSocketName);
		}
	}
	// Fallback: roughly the right hand of a standing character
	return Owner->GetActorLocation() + Owner->GetActorRightVector() * 30.f + FVector(0.f, 0.f, 40.f);
}

FVector UAnanseStaffComponent::ComputeAimPoint(const FVector& From) const
{
	const AActor* Owner = GetOwner();

	// 1) Lock-on target
	if (const UAnanseLockOnComponent* LockOn = Owner ? Owner->FindComponentByClass<UAnanseLockOnComponent>() : nullptr)
	{
		if (LockOn->IsLockedOn())
		{
			return LockOn->GetLockedTargetLocation();
		}
	}

	// 2) Whatever the camera is looking at
	FVector ViewLocation = From;
	FRotator ViewRotation = Owner ? Owner->GetActorRotation() : FRotator::ZeroRotator;
	if (const APawn* Pawn = Cast<APawn>(Owner))
	{
		if (AController* Controller = Pawn->GetController())
		{
			Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
		}
	}

	const FVector End = ViewLocation + ViewRotation.Vector() * MaxAimDistance;
	FHitResult Hit;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseStaffAim), false, Owner);
	if (GetWorld()->LineTraceSingleByChannel(Hit, ViewLocation, End, ECC_Visibility, Params))
	{
		return Hit.ImpactPoint;
	}
	return End;
}

bool UAnanseStaffComponent::ThrowStaff()
{
	AActor* Owner = GetOwner();
	UWorld* World = GetWorld();
	if (!Owner || !World || !StaffClass || ActiveStaff.IsValid())
	{
		return false;
	}

	const FVector SpawnLocation = GetHandLocation();
	const FVector Direction = (ComputeAimPoint(SpawnLocation) - SpawnLocation).GetSafeNormal();
	if (Direction.IsNearlyZero())
	{
		return false;
	}

	FActorSpawnParameters Params;
	Params.Owner = Owner;
	Params.Instigator = Cast<APawn>(Owner);
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;

	AAnanseStaffProjectile* Staff = World->SpawnActor<AAnanseStaffProjectile>(StaffClass, SpawnLocation, Direction.Rotation(), Params);
	if (!Staff)
	{
		return false;
	}

	ActiveStaff = Staff;
	Staff->Launch(this, Direction, ThrowSpeed);

	UE_LOG(LogAnanse, Log, TEXT("Staff thrown towards %s"), *Direction.ToCompactString());
	AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Swing);
	OnStaffThrown.Broadcast();
	return true;
}

bool UAnanseStaffComponent::RecallStaff()
{
	AAnanseStaffProjectile* Staff = ActiveStaff.Get();
	if (!Staff)
	{
		return false;
	}
	Staff->BeginRecall();
	UE_LOG(LogAnanse, Log, TEXT("Staff recalled"));
	OnStaffRecalled.Broadcast();
	return true;
}

void UAnanseStaffComponent::NotifyStaffPinned(AActor* PinnedTo, bool bIsEnemy)
{
	if (bIsEnemy)
	{
		if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(PinnedTo))
		{
			AnanseEffects::ApplyPinned(GetOwnerASC(), TargetASC, PinStunDuration);
			AnanseEffects::ApplyComposureDamage(GetOwnerASC(), TargetASC, UAnanseComposureTuning::Get(this).StaffPin);
		}
		if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(PinnedTo))
		{
			Enemy->ReactToHit(GetOwner()->GetActorLocation(), 0.f);
		}
		OnStaffHitEnemy.Broadcast(PinnedTo, false);
	}
	AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Pin);
	if (AAnansePalmBranch* Branch = Cast<AAnansePalmBranch>(PinnedTo))
	{
		Branch->Provoke(GetOwner());
	}
	UE_LOG(LogAnanse, Log, TEXT("Staff pinned into %s (%s)"), *GetNameSafe(PinnedTo), bIsEnemy ? TEXT("enemy") : TEXT("world"));
	OnStaffPinned.Broadcast(PinnedTo);
}

void UAnanseStaffComponent::NotifyStaffHitOnReturn(AActor* HitActor)
{
	if (UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(HitActor))
	{
		AnanseEffects::ApplyComposureDamage(GetOwnerASC(), TargetASC, UAnanseComposureTuning::Get(this).StaffRecallPass);
	}
	UE_LOG(LogAnanse, Log, TEXT("Returning staff struck %s"), *GetNameSafe(HitActor));
	if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(HitActor))
	{
		Enemy->ReactToHit(HitActor->GetActorLocation() - GetOwner()->GetActorForwardVector() * 50.f, 200.f);
	}
	AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Hit);
	OnStaffHitEnemy.Broadcast(HitActor, true);
}

void UAnanseStaffComponent::NotifyStaffCaught(AAnanseStaffProjectile* Staff)
{
	if (ActiveStaff.Get() == Staff)
	{
		ActiveStaff.Reset();
	}
	UE_LOG(LogAnanse, Log, TEXT("Staff caught"));
	AnanseArt::PlayMove(Cast<ACharacter>(GetOwner()), AnanseArt::EMove::Catch, 0.5f, 1, 0.05f, 0.25f);
	OnStaffCaught.Broadcast();
}
