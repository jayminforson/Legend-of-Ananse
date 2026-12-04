// Legend of Ananse

#include "AnanseEnemyBase.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameplayTags.h"
#include "GameFramework/CharacterMovementComponent.h"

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
	bDefeated = true;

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
	if (UCharacterMovementComponent* Move = GetCharacterMovement())
	{
		if (bPinned)
		{
			Move->StopMovementImmediately();
			Move->DisableMovement();
		}
		else
		{
			Move->SetMovementMode(MOVE_Walking);
		}
	}
	BP_OnPinnedChanged(bPinned);
}

void AAnanseEnemyBase::HandleComposureChanged(const FOnAttributeChangeData& Data)
{
	// Only the server decides; the tag replicates to clients
	if (!HasAuthority())
	{
		return;
	}

	const FGameplayTag BrokenTag = AnanseGameplayTags::State_Composure_Broken;
	const bool bWasBroken = AbilitySystemComponent->HasMatchingGameplayTag(BrokenTag);
	const bool bIsBroken = Data.NewValue <= 0.f;

	if (bIsBroken == bWasBroken)
	{
		return;
	}

	AbilitySystemComponent->SetLooseGameplayTagCount(BrokenTag, bIsBroken ? 1 : 0, EGameplayTagReplicationState::TagOnly);

	OnComposureBrokenChanged.Broadcast(this, bIsBroken);
	BP_OnComposureBrokenChanged(bIsBroken);
}
