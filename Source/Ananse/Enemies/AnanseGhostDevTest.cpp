// Legend of Ananse
//
// Development-only scripted play test for the Hungry Ghost, explosive pots, HUD and debug tools:
//   Ananse.GhostTest
// The ghost notices Ananse, chases and lands a swipe; a well-timed slip is a perfect slip;
// breaking its Composure stuns it; a Twist throws it into a pot that explodes; the staff sets
// off the other pot, which respawns; HUD shows the Twist prompt; Ananse.God and
// Ananse.ResetArena work. Results: GHOSTTEST PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseCombat.h"
#include "AnanseDevTools.h"
#include "AnanseExplosivePot.h"
#include "AnanseGA_Twist.h"
#include "AnanseGhostAIController.h"
#include "AnanseHUDWidget.h"
#include "AnanseHungryGhost.h"
#include "AnanseLockOnComponent.h"
#include "AnansePlayerController.h"
#include "AnanseStaffComponent.h"
#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnanseGhostTest
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TMap<FString, TWeakObjectPtr<AActor>> Actors;
		TArray<TFunction<void()>> Steps;
		TArray<float> Delays;
		int32 Passed = 0;
		int32 Failed = 0;
		float SavedHealth = 0.f;
		float SavedValue = 0.f;
		TArray<EAnanseAttackOutcome> Outcomes;
		FDelegateHandle ResolvedHandle;
		FTimerHandle PollHandle;
		bool bSlipScheduled = false;
		bool bSawNotWindingUp = false;
	};

	static TSharedPtr<FState> GState;

	static void Check(bool bOk, const FString& What)
	{
		if (bOk) { ++GState->Passed; } else { ++GState->Failed; }
		UE_LOG(LogAnanse, Display, TEXT("GHOSTTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	template<typename T> static T* Get(const TCHAR* Label) { return Cast<T>(GState->Actors.FindRef(Label).Get()); }

	static float Attr(AActor* Actor, const FGameplayAttribute& A)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor);
		const UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
		return ASC ? ASC->GetNumericAttribute(A) : -1.f;
	}

	static AAnanseGhostAIController* Brain(AAnanseHungryGhost* G) { return G ? Cast<AAnanseGhostAIController>(G->GetController()) : nullptr; }

	static void Place(const FVector& Location, const FVector& LookAt)
	{
		AAnanseCharacter* P = GState->Player.Get();
		const FRotator Look = (LookAt - Location).Rotation();
		P->GetLockOnComponent()->ClearLockOn();
		P->TeleportTo(Location, FRotator(0.f, Look.Yaw, 0.f));
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(-10.f, Look.Yaw, 0.f)); }
	}

	static void Finish()
	{
		if (GState->World.IsValid())
		{
			GState->World->GetTimerManager().ClearTimer(GState->PollHandle);
		}
		AnanseCombat::OnAttackResolved().Remove(GState->ResolvedHandle);
		UE_LOG(LogAnanse, Display, TEXT("GHOSTTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
	}

	static void RunStep(int32 Index)
	{
		if (!GState->Steps.IsValidIndex(Index) || !GState->World.IsValid() || !GState->Player.IsValid())
		{
			Finish();
			return;
		}
		GState->Steps[Index]();
		FTimerHandle Handle;
		GState->World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Index]() { RunStep(Index + 1); }), GState->Delays[Index], false);
	}

	static void Run(UWorld* World)
	{
		GState = MakeShared<FState>();
		GState->World = World;
		GState->Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		for (TActorIterator<AActor> It(World); It; ++It)
		{
#if WITH_EDITOR
			GState->Actors.Add(It->GetActorLabel(), *It);
#endif
		}
		const bool bReady = GState->Player.IsValid() && Get<AAnanseHungryGhost>(TEXT("HungryGhost_0")) && Get<AAnanseHungryGhost>(TEXT("HungryGhost_1"))
			&& Get<AAnanseHungryGhost>(TEXT("HungryGhost_2")) && Get<AAnanseExplosivePot>(TEXT("ExplosivePot_0")) && Get<AAnanseExplosivePot>(TEXT("ExplosivePot_1"));
		Check(bReady, TEXT("player, three hungry ghosts and two pots present"));
		if (!bReady)
		{
			Finish();
			return;
		}

		GState->ResolvedHandle = AnanseCombat::OnAttackResolved().AddLambda([](AActor* Attacker, AActor* Target, EAnanseAttackOutcome Outcome, float)
		{
			if (Attacker == Get<AActor>(TEXT("HungryGhost_0")) && (GState->bSlipScheduled || GState->PollHandle.IsValid() == false))
			{
				GState->Outcomes.Add(Outcome);
			}
		});

		auto Step = [](float DelayAfter, TFunction<void()> Fn) { GState->Steps.Add(MoveTemp(Fn)); GState->Delays.Add(DelayAfter); };

		// Setup: quiet the attacking dummy, move the other ghosts well away
		Step(0.3f, []()
		{
			if (AAnanseTrainingDummy* Attacker = Get<AAnanseTrainingDummy>(TEXT("TrainingDummy_Attacker"))) { Attacker->bAttacks = false; }
			Get<AActor>(TEXT("HungryGhost_1"))->SetActorLocation(FVector(-1800.f, -1800.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			Get<AActor>(TEXT("HungryGhost_2"))->SetActorLocation(FVector(-1500.f, -1800.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			Check(Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"))->GetController() != nullptr, TEXT("ghost has an AI controller"));
		});

		// A) Notice, chase and land a swipe
		Step(1.0f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			Place(FVector(-500.f, 700.f, 100.f), G->GetActorLocation());
			GState->SavedHealth = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			Brain(G)->SetAIPaused(false);
		});
		Step(3.5f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			Check(G->bAware, FString::Printf(TEXT("ghost noticed Ananse (state %s)"), *UEnum::GetValueAsString(G->GetGhostState())));
		});
		Step(0.3f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			const float Dist = FVector::Dist2D(G->GetActorLocation(), GState->Player->GetActorLocation());
			Check(GState->Outcomes.Num() > 0, FString::Printf(TEXT("ghost chased (now %.0f cm away) and swiped (%d resolved)"), Dist, GState->Outcomes.Num()));
			const float Health = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			Check(GState->Outcomes.Num() > 0 && GState->Outcomes[0] == EAnanseAttackOutcome::Hit && GState->SavedHealth - Health >= G->AttackDamage - 0.1f,
				FString::Printf(TEXT("unslipped swipe hits: %s, Health %.0f -> %.0f"), GState->Outcomes.Num() ? AnanseCombat::OutcomeName(GState->Outcomes[0]) : TEXT("none"), GState->SavedHealth, Health));
		});

		// B) Perfect slip: watch for the next wind-up and slip just before the claw lands
		Step(4.0f, []()
		{
			GState->Outcomes.Reset();
			GState->bSlipScheduled = false;
			GState->bSawNotWindingUp = false;
			GState->World->GetTimerManager().SetTimer(GState->PollHandle, FTimerDelegate::CreateLambda([]()
			{
				AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
				if (G && G->GetAttackPhase() != EAnanseEnemyAttackPhase::Telegraph)
				{
					GState->bSawNotWindingUp = true;
				}
				// Only time the slip from the very start of a wind-up
				if (!GState->bSlipScheduled && GState->bSawNotWindingUp && G && G->GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph)
				{
					GState->bSlipScheduled = true;
					FTimerHandle SlipHandle;
					GState->World->GetTimerManager().SetTimer(SlipHandle, FTimerDelegate::CreateLambda([]() { GState->Player->TrySlip(); }), G->TelegraphTime - 0.06f, false);
				}
			}), 0.01f, true);
		});
		Step(0.1f, []()
		{
			GState->World->GetTimerManager().ClearTimer(GState->PollHandle);
			Check(GState->bSlipScheduled, TEXT("saw the ghost wind up"));
			Check(GState->Outcomes.Contains(EAnanseAttackOutcome::PerfectSlip),
				FString::Printf(TEXT("perfect slip against the ghost (%s)"), GState->Outcomes.Num() ? AnanseCombat::OutcomeName(GState->Outcomes.Last()) : TEXT("no swipe")));
		});

		// C) Break its Composure: it stops and can't attack
		Step(0.5f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			G->GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), 0.f);
		});
		Step(0.1f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			Check(G->IsOpenToTwist() && G->GetGhostState() == EAnanseGhostState::Stunned, FString::Printf(TEXT("broken ghost is stunned (state %s)"), *UEnum::GetValueAsString(G->GetGhostState())));
			Check(!G->CanAttack() && !G->IsAttacking(), TEXT("broken ghost can't attack"));
			Check(G->GetVelocity().Size2D() < 20.f, FString::Printf(TEXT("broken ghost stands still (%.0f cm/s)"), G->GetVelocity().Size2D()));
		});

		// D) Twist it into the pot
		Step(0.3f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			Brain(G)->SetAIPaused(true);
			const FVector Pot = Get<AActor>(TEXT("ExplosivePot_0"))->GetActorLocation();
			G->SetActorLocation(FVector(Pot.X + 250.f, Pot.Y, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			Place(FVector(Pot.X + 450.f, Pot.Y, 100.f), G->GetActorLocation());
			GState->SavedHealth = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			GState->SavedValue = Attr(G, UAnanseAttributeSet::GetHealthAttribute());
		});
		Step(0.3f, []()
		{
			const AAnansePlayerController* PC = Cast<AAnansePlayerController>(GState->Player->GetController());
			const UAnanseHUDWidget* HUD = PC ? Cast<UAnanseHUDWidget>(PC->GetHUDWidget()) : nullptr;
			Check(HUD != nullptr, TEXT("HUD widget on screen"));
			Check(HUD && !HUD->GetTwistPromptText().IsEmpty(), FString::Printf(TEXT("HUD shows the Twist prompt (\"%s\")"), HUD ? *HUD->GetTwistPromptText() : TEXT("")));
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->TryTwist(), TEXT("Twist on the broken ghost"));
			Check(P->LastTwistOutcome == (uint8)EAnanseTwistOutcome::Hazard, FString::Printf(TEXT("outcome next to a pot: %s"), *UEnum::GetValueAsString((EAnanseTwistOutcome)P->LastTwistOutcome)));
		});
		Step(1.5f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			Check(Get<AAnanseExplosivePot>(TEXT("ExplosivePot_0"))->HasExploded(), TEXT("pot exploded when the ghost was thrown into it"));
			const float Now = Attr(G, UAnanseAttributeSet::GetHealthAttribute());
			Check(GState->SavedValue - Now > 1.f, FString::Printf(TEXT("blast hurt the ghost (Health %.0f -> %.0f)"), GState->SavedValue, Now));
			Check(Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute()) >= GState->SavedHealth - 0.1f, TEXT("Ananse outside the blast is unhurt")); // >= : out-of-combat regen may heal
		});

		// E) Staff sets off the other pot; it respawns
		Step(0.3f, []()
		{
			const FVector Pot = Get<AActor>(TEXT("ExplosivePot_1"))->GetActorLocation();
			Place(FVector(Pot.X + 700.f, Pot.Y, 100.f), Pot);
		});
		Step(0.6f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->GetLockOnComponent()->LockOnTo(Get<AActor>(TEXT("ExplosivePot_1"))), TEXT("locked on to a pot"));
			Check(P->GetStaffComponent()->ThrowStaff(), TEXT("staff thrown at the pot"));
		});
		Step(1.5f, []()
		{
			Check(Get<AAnanseExplosivePot>(TEXT("ExplosivePot_1"))->HasExploded(), TEXT("staff hit set off the pot"));
			Check(GState->Player->GetStaffComponent()->HasStaffInHand(), TEXT("staff came back after the blast"));
		});
		Step(9.0f, []() {});
		Step(0.1f, []() { Check(!Get<AAnanseExplosivePot>(TEXT("ExplosivePot_1"))->HasExploded(), TEXT("pot respawned after 10 s")); });

		// F) Debug tools
		Step(0.2f, []()
		{
			GEngine->Exec(GState->World.Get(), TEXT("Ananse.God"));
			Check(GState->Player->IsGodMode(), TEXT("Ananse.God turns god mode on"));
			GEngine->Exec(GState->World.Get(), TEXT("Ananse.God"));
			Check(!GState->Player->IsGodMode(), TEXT("Ananse.God turns it off again"));
			GEngine->Exec(GState->World.Get(), TEXT("Ananse.ResetArena"));
			AnanseDev::PrepareScriptedTest(GState->World.Get());
		});
		Step(0.3f, []()
		{
			AAnanseHungryGhost* G = Get<AAnanseHungryGhost>(TEXT("HungryGhost_0"));
			Check(!G->IsDefeated() && !G->IsOpenToTwist() && FVector::Dist2D(G->GetActorLocation(), G->GetHomeLocation()) < 50.f,
				TEXT("Ananse.ResetArena puts the ghost back at its start, whole"));
			Check(!Get<AAnanseExplosivePot>(TEXT("ExplosivePot_0"))->HasExploded(), TEXT("Ananse.ResetArena restores the pots"));
		});

		RunStep(0);
	}
}

static FAutoConsoleCommandWithWorld GAnanseGhostTestCommand(
	TEXT("Ananse.GhostTest"),
	TEXT("Scripted play test of the Hungry Ghost, explosive pots, HUD prompt and debug tools. Results in the log (GHOSTTEST lines)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		AnanseDev::PrepareScriptedTest(World);
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnanseGhostTest::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
