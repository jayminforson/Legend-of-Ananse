// Legend of Ananse

#include "AnanseEnemyBase.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "AnanseCharacter.h"
#include "AnanseComposureTuning.h"
#include "AnanseGameplayEffects.h"
#include "Ananse.h"
#include "AbilitySystemGlobals.h"
#include "Components/CapsuleComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AAnanseEnemyBase::AAnanseEnemyBase()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UAnanseAttributeSet>(TEXT("AttributeSet"));

	// Enemies without an AI controller (e.g. training dummies) still need movement for yanks and falls
	GetCharacterMovement()->bRunPhysicsWithNoController = true;
}

UAbilitySystemComponent* AAnanseEnemyBase::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

bool AAnanseEnemyBase::IsOpenToTwist() const
{
	return AbilitySystemComponent && AbilitySystemComponent->HasMatchingGameplayTag(AnanseGameplayTags::State_Composure_Broken);
}

FVector AAnanseEnemyBase::GetLockOnLocation_Implementation() const
{
	return GetActorLocation() + FVector(0.f, 0.f, LockOnHeightOffset);
}

bool AAnanseEnemyBase::CanBeLockedOn_Implementation() const
{
	// Defeated enemies drop out of lock-on
	return !bDefeated && (AttributeSet == nullptr || AttributeSet->GetHealth() > 0.f);
}

void AAnanseEnemyBase::BeginPlay()
{
	Super::BeginPlay();
	InitAbilitySystem();
}

void AAnanseEnemyBase::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);
	InitAbilitySystem();
}

void AAnanseEnemyBase::InitAbilitySystem()
{
	if (!AbilitySystemComponent)
	{
		return;
	}

	// The enemy both owns and physically represents its abilities
	AbilitySystemComponent->InitAbilityActorInfo(this, this);

	if (!bAbilitySystemInitialized)
	{
		bAbilitySystemInitialized = true;
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UAnanseAttributeSet::GetComposureAttribute())
			.AddUObject(this, &AAnanseEnemyBase::HandleComposureChanged);
		AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UAnanseAttributeSet::GetHealthAttribute())
			.AddUObject(this, &AAnanseEnemyBase::HandleHealthChanged);
		AbilitySystemComponent->RegisterGameplayTagEvent(AnanseGameplayTags::State_Pinned, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &AAnanseEnemyBase::HandlePinnedTagChanged);
		AbilitySystemComponent->RegisterGameplayTagEvent(AnanseGameplayTags::State_Staggered, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &AAnanseEnemyBase::HandleImmobileTagChanged);
		AbilitySystemComponent->RegisterGameplayTagEvent(AnanseGameplayTags::State_Held, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &AAnanseEnemyBase::HandleImmobileTagChanged);

		if (HasAuthority())
		{
			GetWorldTimerManager().SetTimer(RecoveryTimer, this, &AAnanseEnemyBase::TickComposureRecovery, 0.25f, true);
		}
	}
}

void AAnanseEnemyBase::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue <= 0.f && HasAuthority())
	{
		Defeat();
	}
}

void AAnanseEnemyBase::Defeat()
{
	if (bDefeated)
	{
		return;
	}
	ReleaseFromShield(false);
	bDefeated = true;
	GetWorldTimerManager().ClearTimer(RecoveryTimer);

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 0.f);
		AbilitySystemComponent->SetLooseGameplayTagCount(AnanseGameplayTags::State_Dead, 1, EGameplayTagReplicationState::TagOnly);
	}

	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	SetActorEnableCollision(false);
	SetActorHiddenInGame(true);

	UE_LOG(LogTemp, Log, TEXT("%s defeated"), *GetName());
	OnDefeated.Broadcast(this, true);
}

void AAnanseEnemyBase::HandlePinnedTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	OnPinnedChanged(NewCount > 0);
}

void AAnanseEnemyBase::OnPinnedChanged(bool bPinned)
{
	UpdateMobility();
	BP_OnPinnedChanged(bPinned);
}

void AAnanseEnemyBase::HandleImmobileTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	UpdateMobility();
}

void AAnanseEnemyBase::UpdateMobility()
{
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || !AbilitySystemComponent || bDefeated)
	{
		return;
	}
	FGameplayTagContainer Immobile;
	Immobile.AddTag(AnanseGameplayTags::State_Pinned);
	Immobile.AddTag(AnanseGameplayTags::State_Staggered);
	Immobile.AddTag(AnanseGameplayTags::State_Held);
	if (AbilitySystemComponent->HasAnyMatchingGameplayTags(Immobile))
	{
		Move->StopMovementImmediately();
		Move->DisableMovement();
	}
	else if (Move->MovementMode == MOVE_None)
	{
		Move->SetMovementMode(MOVE_Walking);
	}
}

void AAnanseEnemyBase::TickComposureRecovery()
{
	if (bDefeated || !AbilitySystemComponent || IsHeldAsShield())
	{
		return;
	}
	const UAnanseComposureTuning& Tuning = UAnanseComposureTuning::Get(this);
	const double Now = GetWorld()->GetTimeSeconds();
	const float Current = AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute());
	const float Max = AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetMaxComposureAttribute());

	if (IsOpenToTwist())
	{
		// Pulls itself together if nobody Twists it in time
		if (Now - BrokenSinceTime >= Tuning.BrokenRecoverTime)
		{
			AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), Max);
		}
		return;
	}

	if (Current < Max && Now - LastComposureLossTime >= Tuning.RegenDelay)
	{
		AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), FMath::Min(Max, Current + Tuning.RegenPerSecond * 0.25f));
	}
}

void AAnanseEnemyBase::TwistFlingInto(AAnanseEnemyBase* Target, AActor* Instigator)
{
	if (!Target || bDefeated)
	{
		return;
	}
	FlingTarget = Target;
	FlingInstigator = Instigator;

	// Arc towards the target; impact is resolved when the flight time is up
	FVector To = Target->GetActorLocation() - GetActorLocation();
	const float Distance = To.Size2D();
	const float FlightTime = FMath::Clamp(Distance / 1200.f, 0.25f, 0.8f);
	const float Gravity = FMath::Abs(GetCharacterMovement()->GetGravityZ());
	To.Z = 0.f;
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	LaunchCharacter(To.GetSafeNormal() * (Distance / FlightTime) + FVector(0.f, 0.f, Gravity * FlightTime * 0.5f), true, true);

	GetWorldTimerManager().SetTimer(FlingTimer, this, &AAnanseEnemyBase::HandleFlingImpact, FlightTime, false);
	UE_LOG(LogAnanse, Log, TEXT("Twist: %s flung into %s"), *GetName(), *Target->GetName());
}

void AAnanseEnemyBase::HandleFlingImpact()
{
	AAnanseEnemyBase* Target = FlingTarget.Get();
	if (!Target || Target->IsDefeated())
	{
		return;
	}
	const UAnanseComposureTuning& Tuning = UAnanseComposureTuning::Get(this);
	UAbilitySystemComponent* Source = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(FlingInstigator.Get());
	AnanseEffects::ApplyComposureDamage(Source, AbilitySystemComponent, Tuning.TwistFlingImpact);
	AnanseEffects::ApplyComposureDamage(Source, Target->GetAbilitySystemComponent(), Tuning.TwistFlingImpact);
	AnanseEffects::ApplyTimedTag(Source, Target->GetAbilitySystemComponent(), AnanseGameplayTags::State_Staggered, Tuning.TwistStaggerTime);
	UE_LOG(LogAnanse, Log, TEXT("Twist impact: %s hit %s"), *GetName(), *Target->GetName());
}

void AAnanseEnemyBase::TwistThrowTowards(const FVector& Point, AActor* Instigator)
{
	if (bDefeated)
	{
		return;
	}
	FVector To = Point - GetActorLocation();
	To.Z = 0.f;
	const float Distance = To.Size();
	const float FlightTime = FMath::Clamp(Distance / 1000.f, 0.3f, 0.8f);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	LaunchCharacter(To.GetSafeNormal() * (Distance / FlightTime) + FVector(0.f, 0.f, 250.f), true, true);
	UE_LOG(LogAnanse, Log, TEXT("Twist: %s thrown towards hazard at %s"), *GetName(), *Point.ToCompactString());
}

void AAnanseEnemyBase::TwistHoldAsShield(AAnanseCharacter* Holder, float Duration)
{
	if (!Holder || bDefeated)
	{
		return;
	}
	HeldBy = Holder;
	AbilitySystemComponent->SetLooseGameplayTagCount(AnanseGameplayTags::State_Held, 1, EGameplayTagReplicationState::TagOnly);
	SetActorEnableCollision(false);

	// Tied to Ananse's front, facing out
	AttachToActor(Holder, FAttachmentTransformRules::KeepWorldTransform);
	SetActorRelativeLocation(FVector(95.f, 0.f, 0.f));
	SetActorRelativeRotation(FRotator::ZeroRotator);

	Holder->SetTwistShield(this);
	GetWorldTimerManager().SetTimer(ShieldTimer, FTimerDelegate::CreateUObject(this, &AAnanseEnemyBase::ReleaseFromShield, false), Duration, false);
	UE_LOG(LogAnanse, Log, TEXT("Twist: %s held as a shield by %s for %.1f s"), *GetName(), *Holder->GetName(), Duration);
}

void AAnanseEnemyBase::ReleaseFromShield(bool bAbsorbedHit)
{
	AAnanseCharacter* Holder = HeldBy.Get();
	if (!Holder)
	{
		return;
	}
	HeldBy.Reset();
	GetWorldTimerManager().ClearTimer(ShieldTimer);
	Holder->SetTwistShield(nullptr);

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	SetActorRotation(FRotator(0.f, GetActorRotation().Yaw, 0.f));
	SetActorEnableCollision(true);
	AbilitySystemComponent->SetLooseGameplayTagCount(AnanseGameplayTags::State_Held, 0, EGameplayTagReplicationState::TagOnly);

	// Used up: the trick is over and it gathers itself
	AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(),
		AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetMaxComposureAttribute()));
	UpdateMobility();
	UE_LOG(LogAnanse, Log, TEXT("Twist shield %s released (%s)"), *GetName(), bAbsorbedHit ? TEXT("absorbed a hit") : TEXT("time up"));
}

void AAnanseEnemyBase::HandleComposureChanged(const FOnAttributeChangeData& Data)
{
	// Only the server decides; the tag replicates to clients
	if (!HasAuthority())
	{
		return;
	}

	if (Data.NewValue < Data.OldValue)
	{
		LastComposureLossTime = GetWorld()->GetTimeSeconds();
	}

	const FGameplayTag BrokenTag = AnanseGameplayTags::State_Composure_Broken;
	const bool bWasBroken = AbilitySystemComponent->HasMatchingGameplayTag(BrokenTag);
	const bool bIsBroken = Data.NewValue <= 0.f;

	if (bIsBroken == bWasBroken)
	{
		return;
	}

	AbilitySystemComponent->SetLooseGameplayTagCount(BrokenTag, bIsBroken ? 1 : 0, EGameplayTagReplicationState::TagOnly);
	if (bIsBroken)
	{
		BrokenSinceTime = GetWorld()->GetTimeSeconds();
	}

	OnComposureBrokenChanged.Broadcast(this, bIsBroken);
	BP_OnComposureBrokenChanged(bIsBroken);
}
