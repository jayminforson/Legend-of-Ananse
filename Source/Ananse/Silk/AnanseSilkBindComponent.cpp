// Legend of Ananse

#include "AnanseSilkBindComponent.h"
#include "AnanseBindTarget.h"
#include "AnanseComposureTuning.h"
#include "AnanseEnemyBase.h"
#include "AnanseExplosivePot.h"
#include "AnanseFeedback.h"
#include "AnanseLockOnComponent.h"
#include "AnanseLockOnTarget.h"
#include "AnanseSilkAnchor.h"
#include "Ananse.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "GameFramework/Pawn.h"

UAnanseSilkBindComponent::UAnanseSilkBindComponent()
{
	PrimaryComponentTick.bCanEverTick = false;
}

bool UAnanseSilkBindComponent::IsBindable(const AActor* Actor) const
{
	if (!Actor || Actor == GetOwner())
	{
		return false;
	}
	if (const AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Actor))
	{
		return !Enemy->IsDefeated() && !Enemy->IsHeldAsShield();
	}
	if (const AAnanseExplosivePot* Pot = Cast<AAnanseExplosivePot>(Actor))
	{
		return !Pot->HasExploded();
	}
	if (const IAnanseBindTarget* Target = Cast<IAnanseBindTarget>(Actor))
	{
		return Target->CanBeBound();
	}
	return false;
}

AActor* UAnanseSilkBindComponent::PickSource() const
{
	const APawn* Pawn = Cast<APawn>(GetOwner());
	if (!Pawn)
	{
		return nullptr;
	}
	if (const UAnanseLockOnComponent* LockOn = Pawn->FindComponentByClass<UAnanseLockOnComponent>())
	{
		AActor* Locked = LockOn->GetLockedTarget();
		if (IsBindable(Locked))
		{
			return Locked;
		}
	}
	// Best bindable thing near the centre of view
	FVector ViewLocation = Pawn->GetActorLocation();
	FRotator ViewRotation = Pawn->GetActorRotation();
	if (AController* Controller = Pawn->GetController())
	{
		Controller->GetPlayerViewPoint(ViewLocation, ViewRotation);
	}
	AActor* Best = nullptr;
	float BestDot = FMath::Cos(FMath::DegreesToRadians(30.f));
	for (TActorIterator<AActor> It(GetWorld()); It; ++It)
	{
		AActor* Actor = *It;
		if (!IsBindable(Actor) || FVector::Dist(Actor->GetActorLocation(), Pawn->GetActorLocation()) > BindReach)
		{
			continue;
		}
		const FVector Loc = Actor->Implements<UAnanseLockOnTarget>() ? IAnanseLockOnTarget::Execute_GetLockOnLocation(Actor) : Actor->GetActorLocation();
		const float Dot = FVector::DotProduct(ViewRotation.Vector(), (Loc - ViewLocation).GetSafeNormal());
		if (Dot > BestDot)
		{
			BestDot = Dot;
			Best = Actor;
		}
	}
	return Best;
}

EAnanseBindKind UAnanseSilkBindComponent::Bind()
{
	UWorld* World = GetWorld();
	if (!bUnlocked || !World || World->GetTimeSeconds() - LastBindTime < Cooldown)
	{
		return EAnanseBindKind::None;
	}
	AActor* Source = PickSource();
	if (!Source || FVector::Dist(Source->GetActorLocation(), GetOwner()->GetActorLocation()) > BindReach)
	{
		return EAnanseBindKind::None;
	}

	const FVector From = Source->GetActorLocation();
	auto Nearest = [&](auto Filter, float Range = -1.f) -> AActor*
	{
		AActor* Best = nullptr;
		float BestDist = Range > 0.f ? Range : PartnerRange;
		for (TActorIterator<AActor> It(World); It; ++It)
		{
			AActor* Actor = *It;
			if (Actor == Source || Actor == GetOwner() || !Filter(Actor))
			{
				continue;
			}
			const float Dist = FVector::Dist(Actor->GetActorLocation(), From);
			if (Dist <= BestDist)
			{
				BestDist = Dist;
				Best = Actor;
			}
		}
		return Best;
	};
	auto IsLiveEnemy = [](const AActor* A) { const AAnanseEnemyBase* E = Cast<AAnanseEnemyBase>(A); return E && !E->IsDefeated() && !E->IsHeldAsShield(); };
	auto IsLivePot = [](const AActor* A) { const AAnanseExplosivePot* P = Cast<AAnanseExplosivePot>(A); return P && !P->HasExploded(); };
	auto IsTieable = [](const AActor* A) { return Cast<AAnanseSilkAnchor>(A) || (Cast<IAnanseBindTarget>(A) && Cast<IAnanseBindTarget>(A)->CanBeBound()); };

	EAnanseBindKind Kind = EAnanseBindKind::None;
	AActor* A = Source;
	AActor* B = nullptr;

	if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Source))
	{
		// Something special (e.g. a boss lying along the palm branch) gets first say
		if (AActor* Special = Enemy->GetBindPartnerOverride())
		{
			B = Special;
			Kind = EAnanseBindKind::EnemyToWorld;
		}
		else if ((B = Nearest(IsLiveEnemy)) != nullptr)
		{
			Kind = EAnanseBindKind::EnemyToEnemy;
		}
		else if ((B = Nearest(IsLivePot)) != nullptr)
		{
			// The pot is reeled in to the enemy
			A = B;
			B = Enemy;
			Kind = EAnanseBindKind::PotToEnemy;
		}
		else
		{
			B = Nearest(IsTieable);
			Kind = EAnanseBindKind::EnemyToWorld;
			if (!B)
			{
				B = Enemy; // tied to the ground where it stands
			}
		}
	}
	else if (Cast<AAnanseExplosivePot>(Source))
	{
		if ((B = Nearest(IsLiveEnemy)) != nullptr)
		{
			Kind = EAnanseBindKind::PotToEnemy;
		}
	}
	else if (IAnanseBindTarget* Target = Cast<IAnanseBindTarget>(Source))
	{
		// Objects (a raised trunk) reach a long way: their far end, not their pivot, meets the anchor
		if ((B = Nearest([](const AActor* A) { return Cast<AAnanseSilkAnchor>(A) != nullptr; }, PartnerRange * 2.f)) != nullptr && Target->OnSilkBound(B, GetOwner()))
		{
			Kind = EAnanseBindKind::ObjectToAnchor;
		}
	}

	if (Kind == EAnanseBindKind::None || !B)
	{
		return EAnanseBindKind::None;
	}

	// Let the enemy react (e.g. the boss trick)
	if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Kind == EAnanseBindKind::PotToEnemy ? B : A))
	{
		Enemy->OnSilkBound(Kind == EAnanseBindKind::PotToEnemy ? A : B, GetOwner());
	}

	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
	AAnanseSilkBind* BindActor = World->SpawnActor<AAnanseSilkBind>(AAnanseSilkBind::StaticClass(), From, FRotator::ZeroRotator, Params);
	const float Duration = Kind == EAnanseBindKind::ObjectToAnchor ? 1.5f : UAnanseComposureTuning::Get(this).BindDuration;
	BindActor->Init(Kind, A, B, GetOwner(), Duration);
	LastBind = BindActor;
	LastBindTime = World->GetTimeSeconds();

	AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Pin);
	UE_LOG(LogAnanse, Log, TEXT("Silk bind (%s): %s to %s"), *UEnum::GetValueAsString(Kind), *GetNameSafe(A), *GetNameSafe(B));
	OnBind.Broadcast(Kind, A, B);
	return Kind;
}
