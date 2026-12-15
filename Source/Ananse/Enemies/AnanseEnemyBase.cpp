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
#include "Kismet/GameplayStatics.h"
#include "AnanseFeedback.h"
#include "AnanseArt.h"

AAnanseEnemyBase::AAnanseEnemyBase()
{
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);

	AttributeSet = CreateDefaultSubobject<UAnanseAttributeSet>(TEXT("AttributeSet"));

	// Enemies without an AI controller (e.g. training dummies) still need movement for yanks and falls
	GetCharacterMovement()->bRunPhysicsWithNoController = true;

	// Tick only runs while an attack's hit window is open
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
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
	StartTransform = GetActorTransform();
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
		AbilitySystemComponent->RegisterGameplayTagEvent(AnanseGameplayTags::State_Bound, EGameplayTagEventType::NewOrRemoved)
			.AddUObject(this, &AAnanseEnemyBase::HandleImmobileTagChanged);

		if (HasAuthority())
		{
			GetWorldTimerManager().SetTimer(RecoveryTimer, this, &AAnanseEnemyBase::TickComposureRecovery, 0.25f, true);
		}
	}
}

void AAnanseEnemyBase::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue < Data.OldValue)
	{
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 110.f),
			FString::Printf(TEXT("-%.0f"), Data.OldValue - Data.NewValue), FLinearColor(1.f, 0.35f, 0.25f), 1.1f);
		if (HasAuthority() && Data.NewValue > 0.f)
		{
			OnHealthLost(Data.OldValue - Data.NewValue);
			OnStruck(Data.OldValue - Data.NewValue);
		}
	}
	if (Data.NewValue <= 0.f && HasAuthority())
	{
		if (!CanBeKilledByDamage())
		{
			// Hold at 1: this one has to be beaten another way
			GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 1.f);
			return;
		}
		Defeat();
	}
}

void AAnanseEnemyBase::Defeat()
{
	if (bDefeated)
	{
		return;
	}
	bDefeated = true; // first, so releasing a held shield doesn't finish it twice
	UE_LOG(LogAnanse, Log, TEXT("TUNEKILL %s light hits %d"), *GetClass()->GetName(), LightHitsTaken);
	ReleaseFromShield(false);
	CancelAttack();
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

void AAnanseEnemyBase::ReactToHit(const FVector& From, float Knockback)
{
	if (bDefeated)
	{
		return;
	}
	HitFlashUntil = GetWorld()->GetTimeSeconds() + 0.12;
	OnHitFlashChanged();
	GetWorldTimerManager().SetTimer(HitFlashTimer, FTimerDelegate::CreateWeakLambda(this, [this]() { OnHitFlashChanged(); }), 0.13f, false);

	// The body takes the blow (front, head, side or back), unless it's mid-swing or dazed
	if (!IsAttacking() && !IsImmobilised() && !IsOpenToTwist())
	{
		AnanseArt::PlayHitReaction(this, From, Knockback >= 400.f);
	}

	// A shove along the ground (no launch: being airborne counts as stunned and would cancel attacks);
	// nothing shoves an enemy mid-swing
	if (Knockback * KnockbackScale > 0.f && !IsImmobilised() && !IsHeldAsShield() && !bBeingThrown && !IsAttacking())
	{
		FVector Away = GetActorLocation() - From;
		Away.Z = 0.f;
		GetCharacterMovement()->AddImpulse(Away.GetSafeNormal() * Knockback * KnockbackScale, true);
	}
}

bool AAnanseEnemyBase::IsHitFlashing() const
{
	return GetWorld() && GetWorld()->GetTimeSeconds() < HitFlashUntil;
}

void AAnanseEnemyBase::HandleImmobileTagChanged(const FGameplayTag Tag, int32 NewCount)
{
	UpdateMobility();
	if (NewCount > 0)
	{
		CancelAttack();
	}
}

void AAnanseEnemyBase::UpdateBossBreakFree(float DeltaSeconds)
{
	if (!bIsBoss || bDefeated || !AbilitySystemComponent || IsHeldAsShield() || IsOpenToTwist() || !CanRecoverComposure())
	{
		BossHeldFor = 0.f;
		return;
	}
	const float Now = GetWorld()->GetTimeSeconds();
	if (!IsImmobilised())
	{
		BossHeldFor = FMath::Max(0.f, BossHeldFor - DeltaSeconds * 0.5f);
		return;
	}
	BossHeldFor += DeltaSeconds;
	if (BossHeldFor >= 1.5f || Now < BossFreeUntil)
	{
		if (BossHeldFor >= 1.5f)
		{
			BossFreeUntil = Now + 5.f;
			UE_LOG(LogAnanse, Log, TEXT("%s tears free"), *GetName());
			AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 220.f), TEXT("TEARS FREE"), FLinearColor(1.f, 0.5f, 0.2f), 1.1f);
		}
		BossHeldFor = 0.f;
		AbilitySystemComponent->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
			AnanseGameplayTags::State_Pinned, AnanseGameplayTags::State_Staggered, AnanseGameplayTags::State_Bound }));
	}
}

bool AAnanseEnemyBase::IsImmobilised() const
{
	if (!AbilitySystemComponent)
	{
		return false;
	}
	FGameplayTagContainer Immobile;
	Immobile.AddTag(AnanseGameplayTags::State_Pinned);
	Immobile.AddTag(AnanseGameplayTags::State_Staggered);
	Immobile.AddTag(AnanseGameplayTags::State_Held);
	Immobile.AddTag(AnanseGameplayTags::State_Bound);
	return AbilitySystemComponent->HasAnyMatchingGameplayTags(Immobile);
}

bool AAnanseEnemyBase::CanAttack() const
{
	return !bDefeated && !IsHeldAsShield() && !IsImmobilised() && !IsOpenToTwist() && !bBeingThrown;
}

bool AAnanseEnemyBase::IsInReach(const FVector& Point) const
{
	FVector To = Point - GetActorLocation();
	if (FMath::Abs(To.Z) > 150.f)
	{
		return false;
	}
	To.Z = 0.f;
	if (To.Size() > AttackReach)
	{
		return false;
	}
	const float CosHalf = FMath::Cos(FMath::DegreesToRadians(AttackHalfAngle));
	return To.IsNearlyZero() || FVector::DotProduct(GetActorForwardVector(), To.GetSafeNormal()) >= CosHalf;
}

void AAnanseEnemyBase::SetAttackPhase(EAnanseEnemyAttackPhase NewPhase)
{
	AttackPhase = NewPhase;
	OnAttackPhaseChanged(NewPhase);
}

bool AAnanseEnemyBase::PerformAttack()
{
	if (IsAttacking() || !CanAttack())
	{
		return false;
	}

	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		FVector To = Player->GetActorLocation() - GetActorLocation();
		To.Z = 0.f;
		if (!To.IsNearlyZero())
		{
			SetActorRotation(To.Rotation());
		}
	}

	bResolvedThisSwing = false;
	LastOutcome = EAnanseAttackOutcome::Missed;
	{
		const float Now = GetWorld()->GetTimeSeconds();
		UE_LOG(LogAnanse, Log, TEXT("TUNEATK %s gap %.2f telegraph %.2f damage %.1f sig %d"), *GetClass()->GetName(),
			LastAttackStartTime < 0.f ? -1.f : Now - LastAttackStartTime, TelegraphTime, AttackDamage, bSignatureAttack ? 1 : 0);
		LastAttackStartTime = Now;
	}
	SetAttackPhase(EAnanseEnemyAttackPhase::Telegraph);
	GetWorldTimerManager().SetTimer(AttackPhaseTimer, this, &AAnanseEnemyBase::OpenHitWindow, TelegraphTime, false);
	return true;
}

void AAnanseEnemyBase::OpenHitWindow()
{
	SetAttackPhase(EAnanseEnemyAttackPhase::Window);
	SetActorTickEnabled(true);
	Tick(0.f); // check straight away
	GetWorldTimerManager().SetTimer(AttackPhaseTimer, this, &AAnanseEnemyBase::CloseHitWindow, HitWindowTime, false);
}

void AAnanseEnemyBase::CloseHitWindow()
{
	SetActorTickEnabled(false);
	SetAttackPhase(EAnanseEnemyAttackPhase::Idle);
}

void AAnanseEnemyBase::CancelAttack()
{
	if (!IsAttacking())
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(AttackPhaseTimer);
	CloseHitWindow();
}

void AAnanseEnemyBase::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (AttackPhase != EAnanseEnemyAttackPhase::Window || bResolvedThisSwing || bDefeated)
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const EAnanseAttackOutcome Outcome = AnanseCombat::ResolveEnemyAttack(this, Player, AttackDamage,
		[this](const FVector& Point) { return IsInReach(Point); }, PerfectSlip);
	if (Outcome != EAnanseAttackOutcome::Missed)
	{
		bResolvedThisSwing = true;
		LastOutcome = Outcome;
	}
}

void AAnanseEnemyBase::Landed(const FHitResult& Hit)
{
	Super::Landed(Hit);
	bBeingThrown = false;
	if (bFinishTwistOnLanding)
	{
		FinishTwist();
	}
}

void AAnanseEnemyBase::ResetEnemy()
{
	bDefeated = true; // (cleared below) so releasing a held shield during a reset doesn't defeat it
	ReleaseFromShield(false);
	bFinishTwistOnLanding = false;
	GetWorldTimerManager().ClearTimer(TwistFinishTimer);
	CancelAttack();
	GetWorldTimerManager().ClearTimer(FlingTimer);
	bBeingThrown = false;
	bDefeated = false;

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer::CreateFromArray(TArray<FGameplayTag>{
			AnanseGameplayTags::State_Pinned, AnanseGameplayTags::State_Staggered, AnanseGameplayTags::State_Threaded }));
		AbilitySystemComponent->SetLooseGameplayTagCount(AnanseGameplayTags::State_Dead, 0, EGameplayTagReplicationState::TagOnly);
		AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute()));
		AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetMaxComposureAttribute()));
	}

	SetActorHiddenInGame(false);
	SetActorEnableCollision(true);
	TeleportTo(StartTransform.GetLocation(), StartTransform.Rotator());
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->SetMovementMode(MOVE_Walking);

	if (HasAuthority())
	{
		GetWorldTimerManager().SetTimer(RecoveryTimer, this, &AAnanseEnemyBase::TickComposureRecovery, 0.25f, true);
	}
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
	Immobile.AddTag(AnanseGameplayTags::State_Bound);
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
	if (bDefeated || !AbilitySystemComponent || IsHeldAsShield() || !CanRecoverComposure())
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
	CancelAttack();
	bBeingThrown = true;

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
	FinishTwist();
}

void AAnanseEnemyBase::FinishTwist()
{
	bFinishTwistOnLanding = false;
	GetWorldTimerManager().ClearTimer(TwistFinishTimer);
	if (bDefeated)
	{
		return;
	}
	if (bTwistDefeats)
	{
		UE_LOG(LogAnanse, Log, TEXT("%s finished by the Twist"), *GetName());
		Defeat();
		return;
	}
	// Elites survive a Twist but pay for it, and gather themselves again
	AnanseEffects::ApplyHealthDamage(nullptr, AbilitySystemComponent, TwistDamage);
	AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(),
		AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetMaxComposureAttribute()));
	UE_LOG(LogAnanse, Log, TEXT("%s takes %.0f from the Twist"), *GetName(), TwistDamage);
}

void AAnanseEnemyBase::TwistThrowTowards(const FVector& Point, AActor* Instigator)
{
	if (bDefeated)
	{
		return;
	}
	CancelAttack();
	bBeingThrown = true;
	FVector To = Point - GetActorLocation();
	To.Z = 0.f;
	const float Distance = To.Size();
	const float FlightTime = FMath::Clamp(Distance / 1000.f, 0.3f, 0.8f);
	GetCharacterMovement()->SetMovementMode(MOVE_Falling);
	LaunchCharacter(To.GetSafeNormal() * (Distance / FlightTime) + FVector(0.f, 0.f, 250.f), true, true);
	UE_LOG(LogAnanse, Log, TEXT("Twist: %s thrown towards hazard at %s"), *GetName(), *Point.ToCompactString());
	// Finished when it lands (or after a moment, whatever the hazard did)
	bFinishTwistOnLanding = true;
	GetWorldTimerManager().SetTimer(TwistFinishTimer, this, &AAnanseEnemyBase::FinishTwist, 1.6f, false);
}

void AAnanseEnemyBase::TwistHoldAsShield(AAnanseCharacter* Holder, float Duration)
{
	ShieldDuration = FMath::Max(0.1f, Duration);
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

	// Used up: the shield is spent
	UpdateMobility();
	FinishTwist();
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
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 140.f),
			FString::Printf(TEXT("-%.0f"), Data.OldValue - Data.NewValue), FLinearColor(0.85f, 0.85f, 1.f), 0.9f);
		if (HasAuthority())
		{
			OnComposureLost(Data.OldValue - Data.NewValue);
		}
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
		CancelAttack();
		AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Broken);
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 170.f), TEXT("BROKEN"), FLinearColor(1.f, 0.75f, 0.05f), 1.4f);
		AnanseArt::PlayMove(this, AnanseArt::EMove::Stunned, 0.f, 0, 0.2f, 0.3f); // dazed until the Composure recovers
	}
	else if (bWasBroken)
	{
		AnanseArt::StopAttack(this, 0.3f);
	}

	OnComposureBrokenChanged.Broadcast(this, bIsBroken);
	BP_OnComposureBrokenChanged(bIsBroken);
}

float AAnanseEnemyBase::GetShieldTimeLeft() const
{
	return IsHeldAsShield() ? FMath::Max(0.f, GetWorldTimerManager().GetTimerRemaining(ShieldTimer)) : 0.f;
}

float AAnanseEnemyBase::ShareOfAnanseHealth(float Share) const
{
	const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(UGameplayStatics::GetPlayerPawn(this, 0));
	const UAbilitySystemComponent* PASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
	const float Max = PASC ? PASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute()) : 100.f;
	return Max * Share;
}
