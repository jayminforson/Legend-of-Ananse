// Legend of Ananse

#include "AnanseSilkBind.h"
#include "AnanseComposureTuning.h"
#include "AnanseEnemyBase.h"
#include "AnanseExplosivePot.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnTarget.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "CableComponent.h"
#include "Components/SceneComponent.h"

AAnanseSilkBind::AAnanseSilkBind()
{
	PrimaryActorTick.bCanEverTick = true;
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	SilkLine = CreateDefaultSubobject<UCableComponent>(TEXT("SilkLine"));
	SilkLine->SetupAttachment(RootComponent);
	SilkLine->CableWidth = 1.6f;
	SilkLine->NumSegments = 10;
	SilkLine->NumSides = 4;
	SilkLine->SolverIterations = 2;
	SilkLine->CableGravityScale = 0.1f;
	SilkLine->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

FVector AAnanseSilkBind::EndPoint(const AActor* Actor) const
{
	if (!Actor)
	{
		return GetActorLocation();
	}
	return Actor->Implements<UAnanseLockOnTarget>() ? IAnanseLockOnTarget::Execute_GetLockOnLocation(Actor) : Actor->GetActorLocation();
}

void AAnanseSilkBind::Init(EAnanseBindKind InKind, AActor* InA, AActor* InB, AActor* InBinder, float InDuration)
{
	Kind = InKind;
	A = InA;
	B = InB;
	Binder = InBinder;
	TimeLeft = InDuration;

	UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(InBinder);
	const UAnanseComposureTuning& Tuning = UAnanseComposureTuning::Get(this);
	for (AActor* Actor : { InA, InB })
	{
		if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Actor))
		{
			AnanseEffects::ApplyTimedTag(Source, Enemy->GetAbilitySystemComponent(), AnanseGameplayTags::State_Bound, InDuration);
			Enemy->CancelAttack();
			if (Kind == EAnanseBindKind::EnemyToEnemy)
			{
				AnanseEffects::ApplyComposureDamage(Source, Enemy->GetAbilitySystemComponent(), Tuning.BindTieTogether);
			}
		}
	}
	if (Kind == EAnanseBindKind::PotToEnemy && InA)
	{
		PotStart = InA->GetActorLocation();
		InA->SetActorEnableCollision(false); // slides in without snagging
	}
	SetActorLocation(EndPoint(InA));
}

void AAnanseSilkBind::Drain(float DeltaSeconds)
{
	DrainAccumulator += DeltaSeconds;
	if (DrainAccumulator < 0.5f)
	{
		return;
	}
	const float Amount = UAnanseComposureTuning::Get(this).BindDrainPerSecond * DrainAccumulator;
	DrainAccumulator = 0.f;
	UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Binder.Get());
	for (const TWeakObjectPtr<AActor>& Actor : { A, B })
	{
		if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Actor.Get()))
		{
			if (!Enemy->IsDefeated())
			{
				AnanseEffects::ApplyComposureDamage(Source, Enemy->GetAbilitySystemComponent(), Amount);
			}
		}
	}
}

void AAnanseSilkBind::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	AActor* ActorA = A.Get();
	AActor* ActorB = B.Get();
	TimeLeft -= DeltaSeconds;
	if (!ActorA || !ActorB || TimeLeft <= 0.f)
	{
		if (Kind == EAnanseBindKind::PotToEnemy && ActorA)
		{
			ActorA->SetActorEnableCollision(true);
		}
		Destroy();
		return;
	}

	switch (Kind)
	{
	case EAnanseBindKind::EnemyToEnemy:
	{
		// Reel the two together until they nearly touch
		FVector Between = ActorB->GetActorLocation() - ActorA->GetActorLocation();
		Between.Z = 0.f;
		const float Gap = Between.Size();
		if (Gap > 170.f)
		{
			const FVector Step = Between.GetSafeNormal() * FMath::Min((Gap - 170.f) * 0.5f, 900.f * DeltaSeconds);
			ActorA->SetActorLocation(ActorA->GetActorLocation() + Step, true);
			ActorB->SetActorLocation(ActorB->GetActorLocation() - Step, true);
		}
		Drain(DeltaSeconds);
		break;
	}
	case EAnanseBindKind::EnemyToWorld:
		Drain(DeltaSeconds);
		break;
	case EAnanseBindKind::PotToEnemy:
	{
		// The pot slides in beside the enemy and stays there
		if (PotAlpha < 1.f)
		{
			PotAlpha = FMath::Min(1.f, PotAlpha + DeltaSeconds / 0.45f);
			FVector Target = ActorB->GetActorLocation();
			FVector Side = PotStart - Target;
			Side.Z = 0.f;
			Target += Side.GetSafeNormal() * 90.f;
			Target.Z = PotStart.Z;
			ActorA->SetActorLocation(FMath::Lerp(PotStart, Target, FMath::InterpEaseOut(0.f, 1.f, PotAlpha, 2.f)));
			if (PotAlpha >= 1.f)
			{
				ActorA->SetActorEnableCollision(true);
			}
		}
		break;
	}
	default:
		break;
	}

	// Silk line between the two
	const FVector From = EndPoint(ActorA);
	const FVector To = EndPoint(ActorB);
	SetActorLocation(From);
	SilkLine->SetAttachEndToComponent(RootComponent);
	SilkLine->EndLocation = To - From;
	SilkLine->CableLength = FMath::Max(FVector::Dist(From, To) * 0.97f, 10.f);
}
