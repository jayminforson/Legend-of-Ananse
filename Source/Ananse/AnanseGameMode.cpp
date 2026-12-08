// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnanseGameMode.h"
#include "AnanseSettings.h"
#include "AnanseShrine.h"
#include "Kismet/GameplayStatics.h"

#include "AnansePlayerCharacter.h"
#include "AnansePlayerController.h"
#include "AnanseAttributeSet.h"
#include "AnanseEnemyBase.h"
#include "AnanseLockOnComponent.h"
#include "AnanseStaffComponent.h"
#include "AnanseSilkPullComponent.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "TimerManager.h"

AAnanseGameMode::AAnanseGameMode()
{
	// Pure C++ defaults so maps work without the (gitignored) template Blueprints
	DefaultPawnClass = AAnansePlayerCharacter::StaticClass();
	PlayerControllerClass = AAnansePlayerController::StaticClass();
}

void AAnanseGameMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
	Super::InitGame(MapName, Options, ErrorMessage);
	ContinueShrine = UGameplayStatics::ParseOption(Options, TEXT("shrine"));
}

void AAnanseGameMode::StartPlay()
{
	Super::StartPlay();
	AnanseSettings::ApplyGraphics();
	if (ContinueShrine.IsEmpty())
	{
		return;
	}
	// Continue from Ananse Ntontan: light the saved shrine and come back there
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		APlayerController* PC = GetWorld()->GetFirstPlayerController();
		AAnanseCharacter* Ananse = PC ? Cast<AAnanseCharacter>(PC->GetPawn()) : nullptr;
		for (TActorIterator<AAnanseShrine> It(GetWorld()); It && Ananse; ++It)
		{
			if (It->GetName() == ContinueShrine)
			{
				It->Activate(Ananse);
				RespawnAtCheckpoint(PC);
				UE_LOG(LogAnanse, Log, TEXT("Continue: back at %s"), *ContinueShrine);
				break;
			}
		}
	}), 0.2f, false);
}

void AAnanseGameMode::SetCheckpoint(AActor* Checkpoint, const FTransform& RespawnTransform)
{
	ActiveCheckpoint = Checkpoint;
	CheckpointTransform = RespawnTransform;
	bHasCheckpoint = true;
	UE_LOG(LogAnanse, Log, TEXT("Checkpoint: %s"), *GetNameSafe(Checkpoint));
}

FTransform AAnanseGameMode::GetRespawnTransform(AController* Controller)
{
	if (bHasCheckpoint)
	{
		return CheckpointTransform;
	}
	AActor* Start = FindPlayerStart(Controller);
	return Start ? Start->GetActorTransform() : FTransform::Identity;
}

void AAnanseGameMode::RespawnAtCheckpoint(AController* Controller)
{
	AAnanseCharacter* Ananse = Controller ? Cast<AAnanseCharacter>(Controller->GetPawn()) : nullptr;
	if (!Ananse)
	{
		return;
	}
	GetWorldTimerManager().ClearTimer(DeathTimer);
	bHandlingDeath = false;

	if (UAbilitySystemComponent* ASC = Ananse->GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute()));
	}
	Ananse->GetLockOnComponent()->ClearLockOn();
	Ananse->GetStaffComponent()->RecallStaff();

	const FTransform Where = GetRespawnTransform(Controller);
	Ananse->GetCharacterMovement()->StopMovementImmediately();
	Ananse->TeleportTo(Where.GetLocation() + FVector(0.f, 0.f, 100.f), Where.Rotator());
	Controller->SetControlRotation(FRotator(-10.f, Where.Rotator().Yaw, 0.f));
	if (APlayerController* PC = Cast<APlayerController>(Controller))
	{
		Ananse->EnableInput(PC);
	}

	// Enemies still standing go back to their posts
	for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
	{
		if (!It->IsDefeated())
		{
			It->ResetEnemy();
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("Ananse respawned at %s"), *GetNameSafe(ActiveCheckpoint.Get()));
}

void AAnanseGameMode::HandleAnanseDeath(AAnanseCharacter* Ananse, bool bFell)
{
	if (!Ananse || bHandlingDeath)
	{
		return;
	}
	AController* Controller = Ananse->GetController();
	if (Ananse->IsGodMode())
	{
		// God mode: falls just put you back, no death
		RespawnAtCheckpoint(Controller);
		return;
	}
	bHandlingDeath = true;
	UE_LOG(LogAnanse, Log, TEXT("Ananse %s"), bFell ? TEXT("fell") : TEXT("was struck down"));

	if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(Controller))
	{
		Ananse->DisableInput(PC);
		PC->ShowTextCard(NSLOCTEXT("Ananse", "DeathTitle", "Ananse falls"),
			NSLOCTEXT("Ananse", "DeathBody", "But a spider always finds another thread."), DeathCardTime);
	}
	if (bFell)
	{
		Ananse->GetCharacterMovement()->StopMovementImmediately();
		Ananse->GetCharacterMovement()->DisableMovement();
	}
	GetWorldTimerManager().SetTimer(DeathTimer, FTimerDelegate::CreateWeakLambda(this, [this, WeakController = TWeakObjectPtr<AController>(Controller)]()
	{
		if (AController* C = WeakController.Get())
		{
			if (ACharacter* Character = Cast<ACharacter>(C->GetPawn()))
			{
				Character->GetCharacterMovement()->SetMovementMode(MOVE_Walking);
			}
			RespawnAtCheckpoint(C);
		}
	}), DeathCardTime, false);
}
