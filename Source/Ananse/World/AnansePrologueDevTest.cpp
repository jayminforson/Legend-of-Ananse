// Legend of Ananse
//
// Development-only scripted walk of the Prologue's critical path (god mode on):
//   Ananse.PrologueTest
// Tutorial prompts fire, shrines become checkpoints, the silk-anchor + lever puzzle opens the path
// gate, the Grave-Keeper uses its grave slam and shrugs off pins, its gate opens when it falls, the
// gauntlet's two waves spawn and its gate opens when they are cleared, the herald card shows,
// the anchor-chain climb reaches the top, the end card shows, death respawns at the last shrine,
// and the pause menu pauses. Fights are skipped by defeating enemies directly.
// Results: PROLOGUETEST PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseStaffComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "AnanseDevTools.h"
#include "AnanseGameMode.h"
#include "AnanseOwuoHerald.h"
#include "AnanseGhostAIController.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "AnanseGate.h"
#include "AnanseGhostAIController.h"
#include "AnanseGraveKeeper.h"
#include "AnanseLockOnComponent.h"
#include "AnanseLockOnTarget.h"
#include "AnansePlayerController.h"
#include "AnanseShrine.h"
#include "AnanseSilkAnchor.h"
#include "AnanseSilkLever.h"
#include "AnanseSilkPullComponent.h"
#include "AnanseStoryTrigger.h"
#include "AnanseWaveSpawner.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnansePrologueTest
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TMap<FString, TWeakObjectPtr<AActor>> Actors;
		TArray<TFunction<void()>> Steps;
		TArray<float> Delays;
		int32 Passed = 0, Failed = 0;
		float Saved = 0.f;
	};
	static TSharedPtr<FState> G;

	static void Check(bool bOk, const FString& What)
	{
		bOk ? ++G->Passed : ++G->Failed;
		UE_LOG(LogAnanse, Display, TEXT("PROLOGUETEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}
	template<typename T> static T* Get(const TCHAR* Label) { return Cast<T>(G->Actors.FindRef(Label).Get()); }
	static AAnansePlayerController* PC() { return Cast<AAnansePlayerController>(G->Player->GetController()); }
	static AAnanseGameMode* Mode() { return G->World->GetAuthGameMode<AAnanseGameMode>(); }

	static void Place(const FVector& Location, const FVector& LookAt)
	{
		AAnanseCharacter* P = G->Player.Get();
		const FRotator Look = (LookAt - Location).Rotation();
		P->GetLockOnComponent()->ClearLockOn();
		P->TeleportTo(Location, FRotator(0.f, Look.Yaw, 0.f));
		PC()->SetControlRotation(Look);
	}
	static void PlaceOn(AActor* Trigger) { const FVector L = Trigger->GetActorLocation(); Place(FVector(L.X, L.Y, FMath::Max(L.Z, 100.f)), L + FVector(1000.f, 0.f, 0.f)); }
	static bool Fired(const TCHAR* Label) { const AAnanseStoryTrigger* T = Get<AAnanseStoryTrigger>(Label); return T && T->HasFired(); }

	static void RunStep(int32 Index)
	{
		if (!G->Steps.IsValidIndex(Index) || !G->World.IsValid() || !G->Player.IsValid())
		{
			UE_LOG(LogAnanse, Display, TEXT("PROLOGUETEST DONE: %d passed, %d failed"), G->Passed, G->Failed);
			return;
		}
		G->Steps[Index]();
		FTimerHandle H;
		G->World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([Index]() { RunStep(Index + 1); }), G->Delays[Index], false);
	}

	static void Run(UWorld* World)
	{
		G = MakeShared<FState>();
		G->World = World;
		G->Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		for (TActorIterator<AActor> It(World); It; ++It)
		{
#if WITH_EDITOR
			G->Actors.Add(It->GetActorLabel(), *It);
#endif
		}
		auto Step = [](float After, TFunction<void()> Fn) { G->Steps.Add(MoveTemp(Fn)); G->Delays.Add(After); };

		Step(0.3f, []()
		{
			Check(G->Player.IsValid() && Mode() != nullptr, TEXT("Ananse and the Ananse game mode in Lvl_Prologue"));
			G->Player->SetGodMode(true);
			IConsoleManager::Get().FindConsoleVariable(TEXT("Ananse.DebugSilk"))->Set(1);
		});

		// --- The cast v2 staff in Ananse's hand follows throw and recall: hidden while thrown, back on the catch
		Step(0.3f, []()
		{
			UStaticMeshComponent* Held = G->Player->GetHeldStaffMesh();
			Check(Held && Held->GetStaticMesh() && Held->GetStaticMesh()->GetName() == TEXT("SM_Ananse_Staff") && Held->IsVisible(),
				FString::Printf(TEXT("SM_Ananse_Staff shows in Ananse's hand (%s)"), Held && Held->GetStaticMesh() ? *Held->GetStaticMesh()->GetName() : TEXT("none")));
			Check(G->Player->GetStaffComponent()->ThrowStaff(), TEXT("throw the staff"));
		});
		Step(2.5f, []()
		{
			Check(!G->Player->GetStaffComponent()->HasStaffInHand() && !G->Player->GetHeldStaffMesh()->IsVisible(), TEXT("hand staff hidden while the staff is thrown"));
			Check(G->Player->GetStaffComponent()->RecallStaff(), TEXT("recall the staff"));
		});
		Step(0.1f, []()
		{
			Check(G->Player->GetStaffComponent()->HasStaffInHand() && G->Player->GetHeldStaffMesh()->IsVisible(), TEXT("hand staff back on the catch"));
		});

		// --- A: village tutorials and the first shrine
		for (const TCHAR* Label : { TEXT("Story_Intro"), TEXT("Tutorial_Move"), TEXT("Tutorial_LockOn"), TEXT("Tutorial_Staff"), TEXT("Tutorial_Combat") })
		{
			const FString L(Label);
			Step(0.4f, [L]() { if (AActor* T = Get<AActor>(*L)) { PlaceOn(T); } });
			Step(0.1f, [L]() { Check(Fired(*L), FString::Printf(TEXT("%s fired"), *L)); });
		}
		Step(0.1f, []() { Check(!PC()->GetCardTitle().IsEmpty() || !PC()->GetPromptText().IsEmpty(), TEXT("HUD has a card or prompt to show")); });
		Step(0.4f, []() { Place(Get<AActor>(TEXT("Shrine_Village"))->GetActorLocation() + FVector(0.f, 0.f, 100.f), FVector(5000.f, 0.f, 100.f)); });
		Step(0.1f, []() { Check(Mode()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Village")), TEXT("village shrine is the checkpoint")); });

		// --- B: path fights (skipped) and the anchor + lever puzzle
		Step(0.2f, []()
		{
			for (const TCHAR* L : { TEXT("Path_Ghost_0"), TEXT("Path_Ghost_1"), TEXT("Path_Ghost_2"), TEXT("Path_Ghost_3") })
			{
				if (AAnanseEnemyBase* E = Get<AAnanseEnemyBase>(L)) { E->Defeat(); }
			}
			Check(Get<AAnanseGate>(TEXT("Path_Gate")) && !Get<AAnanseGate>(TEXT("Path_Gate"))->IsOpen(), TEXT("path gate starts closed"));
			Place(FVector(5550.f, -200.f, 100.f), Get<AActor>(TEXT("Puzzle_Anchor"))->GetActorLocation());
		});
		Step(0.6f, []()
		{
			Check(Fired(TEXT("Tutorial_Puzzle")), TEXT("puzzle prompt fired"));
			AAnanseSilkAnchor* Anchor = Get<AAnanseSilkAnchor>(TEXT("Puzzle_Anchor"));
			Check(G->Player->GetSilkPullComponent()->FindAnchorInAim() == Anchor, TEXT("puzzle anchor in the aim cone from the path"));
			Check(G->Player->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::Zip, TEXT("zip up to the ledge"));
		});
		Step(1.3f, []()
		{
			const float FeetZ = G->Player->GetActorLocation().Z - 96.f;
			Check(FeetZ > 480.f, FString::Printf(TEXT("standing on the ledge (feet z %.0f)"), FeetZ));
			AActor* Lever = Get<AActor>(TEXT("Puzzle_Lever"));
			PC()->SetControlRotation((Lever->GetActorLocation() - G->Player->GetActorLocation()).Rotation());
			Check(G->Player->GetLockOnComponent()->LockOnTo(Lever), TEXT("lock on to the lever"));
			Check(G->Player->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::PullLever, TEXT("pull the lever"));
		});
		Step(1.4f, []() { Check(Get<AAnanseGate>(TEXT("Path_Gate"))->IsFullyOpen(), TEXT("path gate opened by the lever")); });
		Step(0.3f, []() { Place(Get<AActor>(TEXT("Shrine_Path"))->GetActorLocation() + FVector(0.f, 0.f, 100.f), FVector(9000.f, 0.f, 100.f)); });
		Step(0.1f, []() { Check(Mode()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Path")), TEXT("path shrine is the checkpoint")); });

		// --- C: the Grave-Keeper
		Step(0.4f, []() { PlaceOn(Get<AActor>(TEXT("Story_GraveKeeper"))); });
		Step(0.9f, []()
		{
			Check(Fired(TEXT("Story_GraveKeeper")), TEXT("Grave-Keeper card fired"));
			AAnanseGraveKeeper* W = Get<AAnanseGraveKeeper>(TEXT("GraveKeeper"));
			const float Health = W->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute());
			Check(FMath::IsNearlyEqual(Health, W->MaxHealthValue), FString::Printf(TEXT("Grave-Keeper has %.0f Health"), Health));
			// Pin resistance
			AnanseEffects::ApplyPinned(nullptr, W->GetAbilitySystemComponent(), 1.5f);
			Check(W->GetAbilitySystemComponent()->HasMatchingGameplayTag(AnanseGameplayTags::State_Pinned), TEXT("Grave-Keeper pinned"));
		});
		Step(1.0f, []()
		{
			AAnanseGraveKeeper* W = Get<AAnanseGraveKeeper>(TEXT("GraveKeeper"));
			Check(!W->GetAbilitySystemComponent()->HasMatchingGameplayTag(AnanseGameplayTags::State_Pinned), TEXT("Grave-Keeper shrugs off the pin well before the normal 1.5 s"));
			// Grave slam
			W->ForceSlamNext();
			Place(W->GetActorLocation() - FVector(220.f, 0.f, 50.f), W->GetActorLocation());
			W->bAware = true;
			Check(W->PerformAttack() && W->IsSlamming() && W->AttackReach >= 500.f && W->AttackHalfAngle >= 180.f,
				FString::Printf(TEXT("grave slam: reach %.0f, all around, wind-up %.1f s"), W->AttackReach, W->TelegraphTime));
		});
		Step(1.5f, []()
		{
			Check(G->Player->IsGodMode(), TEXT("(god mode kept Ananse safe from the slam)"));
			Get<AAnanseEnemyBase>(TEXT("GraveKeeper"))->Defeat();
		});
		Step(1.2f, []() { Check(Get<AAnanseGate>(TEXT("Wraith_Gate"))->IsOpen(), TEXT("arena gate opens when the Grave-Keeper falls")); });
		Step(0.3f, []() { Place(Get<AActor>(TEXT("Shrine_Wraith"))->GetActorLocation() + FVector(0.f, 0.f, 100.f), FVector(12000.f, 400.f, 100.f)); });
		Step(0.1f, []() { Check(Mode()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Wraith")), TEXT("Grave-Keeper shrine is the checkpoint")); });

		// --- D: gauntlet waves
		Step(0.4f, []() { PlaceOn(Get<AActor>(TEXT("Story_Gauntlet"))); });
		Step(0.3f, []() { PlaceOn(Get<AActor>(TEXT("Gauntlet_Waves"))); });
		Step(0.6f, []()
		{
			AAnanseWaveSpawner* S = Get<AAnanseWaveSpawner>(TEXT("Gauntlet_Waves"));
			Check(Fired(TEXT("Story_Gauntlet")), TEXT("gauntlet card fired"));
			Check(S->GetCurrentWave() == 0 && S->GetAliveEnemies().Num() == 3, FString::Printf(TEXT("wave 1 spawned (%d ghosts)"), S->GetAliveEnemies().Num()));
			for (const TWeakObjectPtr<AAnanseEnemyBase>& E : S->GetAliveEnemies()) { if (E.IsValid()) { E->Defeat(); } }
		});
		Step(1.0f, []()
		{
			AAnanseWaveSpawner* S = Get<AAnanseWaveSpawner>(TEXT("Gauntlet_Waves"));
			Check(S->GetCurrentWave() == 1 && S->GetAliveEnemies().Num() == 3, TEXT("wave 2 spawned after wave 1 fell"));
			for (const TWeakObjectPtr<AAnanseEnemyBase>& E : S->GetAliveEnemies()) { if (E.IsValid()) { E->Defeat(); } }
		});
		Step(1.6f, []()
		{
			Check(Get<AAnanseWaveSpawner>(TEXT("Gauntlet_Waves"))->IsCleared(), TEXT("gauntlet cleared"));
			Check(Get<AAnanseGate>(TEXT("Gauntlet_Gate"))->IsOpen(), TEXT("gauntlet gate opens"));
		});

		// --- death and respawn at the last shrine; pause menu
		Step(3.5f, []()
		{
			G->Player->SetGodMode(false);
			G->Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 0.f);
			Check(Mode()->IsHandlingDeath() && PC()->GetCardTitle().ToString().Contains(TEXT("falls")), TEXT("death card shown at 0 Health"));
		});
		Step(0.2f, []()
		{
			const float Dist = FVector::Dist2D(G->Player->GetActorLocation(), Get<AActor>(TEXT("Shrine_Wraith"))->GetActorLocation());
			const float Health = G->Player->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute());
			Check(Dist < 400.f && Health > 99.f, FString::Printf(TEXT("respawned at the Grave-Keeper shrine (%.0f cm) with full Health"), Dist));
			PC()->SetPauseMenuOpen(true);
			Check(UGameplayStatics::IsGamePaused(G->World.Get()) && PC()->IsPauseMenuOpen(), TEXT("pause menu pauses the game"));
			PC()->SetPauseMenuOpen(false);
			Check(!UGameplayStatics::IsGamePaused(G->World.Get()), TEXT("resume unpauses"));
		});

		// --- E: the herald (a fight Ananse can't win), the climb, the end card
		Step(0.4f, []() { PlaceOn(Get<AActor>(TEXT("Shrine_Herald"))); });
		Step(0.3f, []() { Check(Mode()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Herald")), TEXT("a shrine before the herald's arena")); PlaceOn(Get<AActor>(TEXT("Story_Herald"))); });
		Step(0.3f, []()
		{
			Check(Fired(TEXT("Story_Herald")) && PC()->GetCardTitle().ToString().Contains(TEXT("herald")), FString::Printf(TEXT("herald card (\"%s\")"), *PC()->GetCardTitle().ToString()));
			AAnanseOwuoHerald* H = Get<AAnanseOwuoHerald>(TEXT("OwuoHerald"));
			Check(H && H->bIsBoss && !H->IsDefeated(), TEXT("Owuo's herald is here, a boss"));
			if (AAnanseGhostAIController* AI = H ? Cast<AAnanseGhostAIController>(H->GetController()) : nullptr) { AI->SetAIPaused(false); }
		});
		Step(3.0f, []()
		{
			AAnanseOwuoHerald* H = Get<AAnanseOwuoHerald>(TEXT("OwuoHerald"));
			Check(H->IsFightStarted(), TEXT("the herald fight starts when Ananse comes"));
			G->Saved = H->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute());
			AnanseEffects::ApplyHealthDamage(G->Player->GetAbilitySystemComponent(), H->GetAbilitySystemComponent(), 300.f);
		});
		Step(0.3f, []()
		{
			AAnanseOwuoHerald* H = Get<AAnanseOwuoHerald>(TEXT("OwuoHerald"));
			const float Lost = G->Saved - H->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute());
			Check(Lost > 0.f && Lost < 60.f && !H->IsDefeated(), FString::Printf(TEXT("blows land but barely mark him (a 300 blow took %.0f)"), Lost));
			H->ForceEndForTest();
		});
		Step(6.0f, []() { Check(PC()->GetCardTitle().ToString().Contains(TEXT("takes Ntikuma")), FString::Printf(TEXT("scripted loss card (\"%s\")"), *PC()->GetCardTitle().ToString())); });
		Step(0.3f, []()
		{
			AAnanseOwuoHerald* H = Get<AAnanseOwuoHerald>(TEXT("OwuoHerald"));
			Check(H->HasTakenNtikuma() && H->IsDefeated(), TEXT("the herald rises away with Ntikuma"));
			Check(Get<AActor>(TEXT("Ntikuma_Taken"))->IsHidden(), TEXT("Ntikuma is gone"));
			Check(G->Player->InputEnabled(), TEXT("Ananse can move again"));
		});
		Step(0.3f, []() { Place(FVector(13050.f, 400.f, 100.f), Get<AActor>(TEXT("Climb_Anchor_0"))->GetActorLocation()); });
		for (int32 i = 0; i < 4; ++i)
		{
			Step(0.5f, [i]()
			{
				AActor* Anchor = Get<AActor>(*FString::Printf(TEXT("Climb_Anchor_%d"), i));
				PC()->SetControlRotation((IAnanseLockOnTarget::Execute_GetLockOnLocation(Anchor) - G->Player->GetActorLocation()).Rotation());
			});
			Step(1.4f, [i]()
			{
				// Aim again right before pulling (landing can turn the camera)
				AActor* Anchor = Get<AActor>(*FString::Printf(TEXT("Climb_Anchor_%d"), i));
				PC()->SetControlRotation((IAnanseLockOnTarget::Execute_GetLockOnLocation(Anchor) - G->Player->GetActorLocation()).Rotation());
				G->Player->GetLockOnComponent()->LockOnTo(Anchor); // locked: the pull can't pick another anchor in the cone
				Check(G->Player->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::Zip, FString::Printf(TEXT("climb: zip to anchor %d"), i + 1));
			});
			Step(0.1f, [i]()
			{
				const AAnanseSilkAnchor* Anchor = Get<AAnanseSilkAnchor>(*FString::Printf(TEXT("Climb_Anchor_%d"), i));
				const float Off = FVector::Dist2D(G->Player->GetActorLocation(), Anchor->GetLandingLocation());
				Check(Off < 80.f && FMath::Abs(G->Player->GetActorLocation().Z - 96.f - Anchor->GetLandingLocation().Z) < 40.f,
					FString::Printf(TEXT("climb: on tower %d (z %.0f)"), i + 1, G->Player->GetActorLocation().Z - 96.f));
			});
		}
		Step(0.6f, []()
		{
			const AAnanseStoryTrigger* End = Get<AAnanseStoryTrigger>(TEXT("Story_End"));
			Check(End && End->HasFired(), TEXT("top of the climb reached (end trigger)"));
			Check(End && End->NextLevel == FName(TEXT("Lvl_Act1_Tano")), TEXT("the Prologue's end card leads on to Act I (Lvl_Act1_Tano)"));
		});

		RunStep(0);
	}
}

static FAutoConsoleCommandWithWorld GAnansePrologueTestCommand(TEXT("Ananse.PrologueTest"),
	TEXT("Scripted walk of the Prologue's critical path with god mode. Results in the log (PROLOGUETEST lines)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		AnanseDev::PrepareScriptedTest(World);
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnansePrologueTest::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
