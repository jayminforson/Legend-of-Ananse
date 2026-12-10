// Legend of Ananse

#include "AnanseOwuoHerald.h"
#include "AnanseArt.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseFeedback.h"
#include "AnanseGameMode.h"
#include "AnanseGhostAIController.h"
#include "AnanseLockOnComponent.h"
#include "AnansePlayerController.h"
#include "AnanseSettings.h"
#include "AnanseStoryFigure.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

AAnanseOwuoHerald::AAnanseOwuoHerald()
{
	CameraPullBack = 220.f;
	CameraRaise = 90.f;
	CameraBodyRadius = 45.f;
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.4f));
	DisplayName = NSLOCTEXT("Ananse", "HeraldBoss", "Owuo's Herald");
	bIsBoss = true;
	bTwistable = false;
	bTwistDefeats = false;
	KnockbackScale = 0.f;
	ChaseSpeed = 260.f;
	SightRange = 1500.f;
	LoseInterestRange = 4000.f;
	AttackStartRange = 300.f;
	RecoverTime = 0.9f;
	NoticeTime = 1.2f;
	PatrolOffsets.Reset(); // he waits for Ananse
	LockOnHeightOffset = 90.f;
	PaleColor = FLinearColor(0.35f, 0.04f, 0.04f);
	TelegraphColor = FLinearColor(0.9f, 0.85f, 0.75f);
	ArtMesh = FSoftObjectPath(AnanseArt::OwuoHerald);
	ArtMeshScale = 1.39f;
	ArtRimColor = FLinearColor(0.8f, 0.1f, 0.05f);
}

void AAnanseOwuoHerald::BeginPlay()
{
	Super::BeginPlay();
	ApplyStats();
	OnComposureBrokenChanged.AddUniqueDynamic(this, &AAnanseOwuoHerald::HandleHeraldBroken);
	float Best = 1500.f;
	for (TActorIterator<AAnanseStoryFigure> It(GetWorld()); It; ++It)
	{
		const float D = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		if (It->Figure == EAnanseFigureKind::Owuo && D < 3000.f)
		{
			OwuoFigure = *It;
			OwuoFigure->SetActorHiddenInGame(true);
		}
		if (It->Figure == EAnanseFigureKind::Ntikuma && D < Best)
		{
			Best = D;
			Ntikuma = *It;
		}
	}
	GetWorldTimerManager().SetTimer(FightTimer, this, &AAnanseOwuoHerald::FightTick, 0.1f, true);
}

void AAnanseOwuoHerald::ApplyStats()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxComposureAttribute(), MaxComposureValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), MaxComposureValue);
	}
}

void AAnanseOwuoHerald::ResetEnemy()
{
	// Ananse came back from the shrine: the herald waits again, but the fight's clock and hits stand
	Super::ResetEnemy();
	ApplyStats();
}

void AAnanseOwuoHerald::Speak(const FText& Line, float Duration)
{
	if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(UGameplayStatics::GetPlayerController(this, 0)))
	{
		PC->ShowSubtitle(DisplayName, Line, Duration);
	}
}

FText AAnanseOwuoHerald::GetNotTwistableHint() const
{
	return NSLOCTEXT("Ananse", "HeraldNoTwist", "Death's messenger can't be Twisted. Stand your ground.");
}

void AAnanseOwuoHerald::OnHealthLost(float Amount)
{
	if (Amount <= 0.f || bEnding)
	{
		return;
	}
	++HitsTaken;
	// Blows barely mark him
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), FMath::Min(MaxHealthValue, ASC->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute()) + Amount * DamageResist));
	if (!bSaidMid && HitsTaken >= 4)
	{
		bSaidMid = true;
		Speak(NSLOCTEXT("Ananse", "HeraldMid", "Strike all you like, spider. Death does not bleed."));
	}
}

void AAnanseOwuoHerald::OnComposureLost(float Amount)
{
	if (Amount <= 0.f)
	{
		return;
	}
	// Tricks barely shake him either
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), FMath::Min(MaxComposureValue, ASC->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute()) + Amount * 0.6f));
}

void AAnanseOwuoHerald::HandleHeraldBroken(AAnanseEnemyBase* Enemy, bool bBroken)
{
	if (!bBroken)
	{
		return;
	}
	// He laughs it off a moment later
	FTimerHandle H;
	GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), MaxComposureValue);
	}), 1.2f, false);
}

int32 AAnanseOwuoHerald::GetAttackClip() const
{
	const bool bThisIsCall = ((AttackCount + 1) % 3) == 0;
	return bThisIsCall ? 3 : (SwingCount % 2);
}

bool AAnanseOwuoHerald::PerformAttack()
{
	if (bEnding)
	{
		return false;
	}
	const int32 Move = AttackCount % 5;
	const bool bNextIsCall = Move == 2;
	bSignatureAttack = Move == 4;
	float Damage;
	if (bSignatureAttack)
	{
		// Owuo's Toll: the signature - a long roll on the death drum, then a crushing blow (about 40%)
		TelegraphTime = 1.6f;
		AttackReach = 600.f;
		AttackHalfAngle = 180.f;
		Damage = ShareOfAnanseHealth(0.4f);
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 280.f), TEXT("OWUO'S TOLL - SLIP IT!"), FLinearColor(1.f, 0.15f, 0.1f), 1.6f);
	}
	else if (bNextIsCall)
	{
		// Owuo's call: a slow, wide blast of the death drum - slip it
		TelegraphTime = 1.1f;
		AttackReach = 560.f;
		AttackHalfAngle = 180.f;
		Damage = 12.f;
	}
	else if (Move == 1)
	{
		// Rattle sweep: quick, sideways
		TelegraphTime = 0.55f;
		AttackReach = 360.f;
		AttackHalfAngle = 100.f;
		Damage = 9.f;
	}
	else
	{
		// Drum strike
		TelegraphTime = 0.7f;
		AttackReach = 320.f;
		AttackHalfAngle = 75.f;
		Damage = 8.f;
	}
	// His blows never take the last of Ananse's Health: the Prologue ends with a loss, not a death
	if (const AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		const float Health = Ananse->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute());
		const float Scale = FMath::Max(0.05f, AnanseSettings::DamageTakenScale());
		Damage = FMath::Clamp((Health - 12.f) / Scale, 0.f, Damage);
	}
	AttackDamage = Damage;
	if (!Super::PerformAttack())
	{
		return false;
	}
	bCall = bNextIsCall;
	AttackCount++;
	UE_LOG(LogAnanse, Log, TEXT("Herald winds up %s"), bSignatureAttack ? TEXT("OWUO'S TOLL") : (bCall ? TEXT("OWUO'S CALL") : TEXT("a drum strike")));
	return true;
}

void AAnanseOwuoHerald::FightTick()
{
	constexpr float Dt = 0.1f;
	AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0));
	if (RiseTime >= 0.f)
	{
		// Rising into the sky with the boy
		RiseTime += Dt;
		const float A = FMath::Clamp(RiseTime / 3.5f, 0.f, 1.f);
		const FVector Up(0.f, 0.f, 1800.f * FMath::InterpEaseIn(0.f, 1.f, A, 2.f));
		SetActorLocation(RiseFrom + Up, false, nullptr, ETeleportType::TeleportPhysics);
		if (Ntikuma)
		{
			Ntikuma->SetActorLocation(NtikumaFrom + Up);
		}
		if (A >= 1.f)
		{
			RiseTime = -1.f;
			GetWorldTimerManager().ClearTimer(FightTimer);
			if (Ntikuma)
			{
				Ntikuma->SetActorHiddenInGame(true);
			}
			if (OwuoFigure)
			{
				OwuoFigure->SetActorHiddenInGame(true);
			}
			Defeat(); // gone from the fight (a scripted loss, not a win)
			bTookNtikuma = true;
			UE_LOG(LogAnanse, Log, TEXT("HERALD has taken Ntikuma into the sky"));
			if (Ananse)
			{
				if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(Ananse->GetController()))
				{
					Ananse->EnableInput(PC);
					PC->SetObjective(NSLOCTEXT("Ananse", "ClimbObjective", "Follow Ntikuma up the thread"));
					PC->ShowPrompt(NSLOCTEXT("Ananse", "ClimbAfterHerald", "Zip up: L1 by each anchor"), 6.f);
				}
			}
		}
		return;
	}
	if (bEnding || IsDefeated() || !Ananse)
	{
		return;
	}
	if (!bStarted)
	{
		if (bAware)
		{
			bStarted = true;
			UE_LOG(LogAnanse, Log, TEXT("HERALD fight starts"));
			Speak(NSLOCTEXT("Ananse", "HeraldIntro", "Kweku Ananse. Owuo has sent for the boy. Stand aside."), 5.f);
		}
		return;
	}
	const AAnanseGameMode* GameMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>();
	if (GameMode && GameMode->IsHandlingDeath())
	{
		return;
	}
	FightTime += Dt;
	const float Health = Ananse->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute());
	if (FightTime >= FightLength)
	{
		TakeNtikuma(TEXT("time"));
	}
	else if (FightTime >= MinFightTime && HitsTaken >= HitsToEnd)
	{
		TakeNtikuma(TEXT("hits"));
	}
	else if (FightTime >= MinFightTime && Health <= EndAtPlayerHealth)
	{
		TakeNtikuma(TEXT("Ananse worn down"));
	}
}

void AAnanseOwuoHerald::TakeNtikuma(const TCHAR* Why)
{
	if (bEnding)
	{
		return;
	}
	bEnding = true;
	UE_LOG(LogAnanse, Log, TEXT("HERALD takes Ntikuma (scripted loss: %s, after %.1f s, %d hits)"), Why, FightTime, HitsTaken);
	CancelAttack();
	if (AAnanseGhostAIController* AI = Cast<AAnanseGhostAIController>(GetController()))
	{
		AI->SetAIPaused(true);
	}
	GetCharacterMovement()->StopMovementImmediately();
	GetCharacterMovement()->DisableMovement();
	SetActorEnableCollision(false);

	if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerPawn(this, 0)))
	{
		// Death's drum throws Ananse down
		Ananse->GetLockOnComponent()->ClearLockOn();
		Ananse->GetCharacterMovement()->StopMovementImmediately();
		Ananse->LaunchCharacter((Ananse->GetActorLocation() - GetActorLocation()).GetSafeNormal2D() * 700.f + FVector(0.f, 0.f, 300.f), true, true);
		Ananse->AddCameraShake(14.f);
		if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(Ananse->GetController()))
		{
			Ananse->DisableInput(PC);
			// [DRAFT story] see Docs/story/act1_cards.md
			PC->ShowTextCard(NSLOCTEXT("Ananse", "HeraldTakesTitle", "Owuo takes Ntikuma"),
				NSLOCTEXT("Ananse", "HeraldTakesBody", "[Cutscene] The herald lifts Ntikuma into the sky, towards the house of Owuo."), 6.f);
		}
	}
	AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 260.f), TEXT("OWUO'S WILL"), FLinearColor(0.9f, 0.15f, 0.1f), 2.f);
	if (OwuoFigure)
	{
		OwuoFigure->SetActorHiddenInGame(false); // Death himself, watching from the sky road
	}
	Speak(NSLOCTEXT("Ananse", "HeraldEnd", "Owuo's house is waiting. The boy comes with me."), 5.f);

	FTimerHandle RiseHandle;
	GetWorldTimerManager().SetTimer(RiseHandle, FTimerDelegate::CreateWeakLambda(this, [this]()
	{
		RiseFrom = GetActorLocation();
		NtikumaFrom = Ntikuma ? Ntikuma->GetActorLocation() : FVector::ZeroVector;
		RiseTime = 0.f;
	}), 1.5f, false);
}
