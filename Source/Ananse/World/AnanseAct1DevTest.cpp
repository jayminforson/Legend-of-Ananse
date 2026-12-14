// Legend of Ananse
//
// Development-only scripted walk of the Act I slice (Lvl_Act1_Tano), god mode on:
//   Ananse.Act1Test
// Act card and Silk Bind tutorial; the three binds (enemy to enemy, pot to enemy, enemy to post);
// the river current; the bind bridge; the grove shrine; Onini - phase 1 resists damage and Composure,
// three avoided attacks start phase 2, broken Composure starts the trick, a staff pin in the palm
// branch makes him stretch out along it, and a bind ties him to it.
// Results: ACT1TEST PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseBindBridge.h"
#include "AnanseCharacter.h"
#include "AnanseDevTools.h"
#include "AnanseExplosivePot.h"
#include "AnanseGameMode.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "AnanseGhostAIController.h"
#include "AnanseLockOnComponent.h"
#include "AnanseOnini.h"
#include "AnansePalmBranch.h"
#include "AnansePlayerController.h"
#include "AnanseSilkBindComponent.h"
#include "AnanseStaffComponent.h"
#include "AnanseStaffProjectile.h"
#include "AnanseStoryTrigger.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnanseAct1Test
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
		FVector SavedLoc = FVector::ZeroVector;
	};
	static TSharedPtr<FState> G;

	static void Check(bool bOk, const FString& What)
	{
		bOk ? ++G->Passed : ++G->Failed;
		UE_LOG(LogAnanse, Display, TEXT("ACT1TEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}
	template<typename T> static T* Get(const TCHAR* Label) { return Cast<T>(G->Actors.FindRef(Label).Get()); }
	static bool GBindPath = false;
	static AAnansePlayerController* PC() { return Cast<AAnansePlayerController>(G->Player->GetController()); }
	/** Screenshot with the HUD (Saved/Screenshots) so a person can see each beat */
	static void Shot(const TCHAR* What) { UE_LOG(LogAnanse, Display, TEXT("ACT1TEST SHOT: %s"), What); PC()->ConsoleCommand(TEXT("shot showui"), true); }
	static float Attr(AActor* A, const FGameplayAttribute& Attribute)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(A);
		return ASI && ASI->GetAbilitySystemComponent() ? ASI->GetAbilitySystemComponent()->GetNumericAttribute(Attribute) : -1.f;
	}
	static bool HasTag(AActor* A, const FGameplayTag& Tag)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(A);
		return ASI && ASI->GetAbilitySystemComponent() && ASI->GetAbilitySystemComponent()->HasMatchingGameplayTag(Tag);
	}
	static void Place(const FVector& Location, const FVector& LookAt)
	{
		AAnanseCharacter* P = G->Player.Get();
		const FRotator Look = (LookAt - Location).Rotation();
		P->GetLockOnComponent()->ClearLockOn();
		P->TeleportTo(Location, FRotator(0.f, Look.Yaw, 0.f));
		PC()->SetControlRotation(Look);
	}
	static EAnanseBindKind BindOn(AActor* Target)
	{
		G->Player->GetLockOnComponent()->LockOnTo(Target);
		return G->Player->GetSilkBindComponent()->Bind();
	}
	static FString KindName(EAnanseBindKind K) { return UEnum::GetValueAsString(K); }

	static void RunStep(int32 Index)
	{
		if (!G->Steps.IsValidIndex(Index) || !G->World.IsValid() || !G->Player.IsValid())
		{
			UE_LOG(LogAnanse, Display, TEXT("ACT1TEST DONE: %d passed, %d failed"), G->Passed, G->Failed);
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
			Check(G->Player.IsValid() && Get<AAnanseOnini>(TEXT("Onini")) && Get<AAnansePalmBranch>(TEXT("PalmBranch")), TEXT("Ananse, Onini and the palm branch in Lvl_Act1_Tano"));
			G->Player->SetGodMode(true);
			Check(Get<AAnanseStoryTrigger>(TEXT("Story_Act1"))->HasFired(), TEXT("Act I card shown at the start"));
			Shot(TEXT("01 The floodplain reed beds"));
			Place(Get<AActor>(TEXT("Tutorial_Bind"))->GetActorLocation() + FVector(0.f, 0.f, -50.f), FVector(3000.f, 0.f, 100.f));
		});
		Step(0.4f, []() { Check(Get<AAnanseStoryTrigger>(TEXT("Tutorial_Bind"))->HasFired(), TEXT("Silk Bind tutorial prompt")); });

		// --- binds
		Step(0.2f, []()
		{
			AActor* S0 = Get<AActor>(TEXT("Spirit_0"));
			Place(S0->GetActorLocation() - FVector(500.f, 0.f, 0.f), S0->GetActorLocation());
			G->Saved = Attr(S0, UAnanseAttributeSet::GetComposureAttribute());
		});
		Step(1.2f, []()
		{
			Shot(TEXT("02 River spirits and young snakes"));
			const EAnanseBindKind K = BindOn(Get<AActor>(TEXT("Spirit_0")));
			Check(K == EAnanseBindKind::EnemyToEnemy, FString::Printf(TEXT("bind a river spirit: %s"), *KindName(K)));
		});
		Step(1.5f, []()
		{
			AActor* S0 = Get<AActor>(TEXT("Spirit_0"));
			AActor* S1 = Get<AActor>(TEXT("Spirit_1"));
			Check(FVector::Dist2D(S0->GetActorLocation(), S1->GetActorLocation()) < 320.f, FString::Printf(TEXT("the two spirits reeled together (%.0f cm apart)"), FVector::Dist2D(S0->GetActorLocation(), S1->GetActorLocation())));
			Check(HasTag(S0, AnanseGameplayTags::State_Bound) && HasTag(S1, AnanseGameplayTags::State_Bound), TEXT("both spirits bound (State.Bound)"));
			Check(G->Saved - Attr(S0, UAnanseAttributeSet::GetComposureAttribute()) >= 20.f, FString::Printf(TEXT("tying them together drains Composure (%.0f -> %.0f)"), G->Saved, Attr(S0, UAnanseAttributeSet::GetComposureAttribute())));
		});
		Step(0.2f, []()
		{
			AActor* Pot = Get<AActor>(TEXT("Floodplain_Pot"));
			Place(Pot->GetActorLocation() - FVector(600.f, 0.f, -55.f), Pot->GetActorLocation());
		});
		Step(1.2f, []()
		{
			const EAnanseBindKind K = BindOn(Get<AActor>(TEXT("Floodplain_Pot")));
			Check(K == EAnanseBindKind::PotToEnemy, FString::Printf(TEXT("bind the pot: %s"), *KindName(K)));
		});
		Step(1.0f, []()
		{
			const AActor* Pot = Get<AActor>(TEXT("Floodplain_Pot"));
			float Nearest = 99999.f;
			for (TActorIterator<AAnanseEnemyBase> It(G->World.Get()); It; ++It) { Nearest = FMath::Min(Nearest, (float)FVector::Dist2D(It->GetActorLocation(), Pot->GetActorLocation())); }
			Check(Nearest < 200.f, FString::Printf(TEXT("pot reeled in beside an enemy (%.0f cm)"), Nearest));
		});
		Step(0.2f, []()
		{
			for (const TCHAR* L : { TEXT("FarSnake_0"), TEXT("FarSnake_1"), TEXT("FarSnake_2") }) { Get<AAnanseEnemyBase>(L)->Defeat(); }
			AActor* S2 = Get<AActor>(TEXT("Spirit_2"));
			Place(S2->GetActorLocation() - FVector(500.f, 0.f, 0.f), S2->GetActorLocation());
		});
		Step(1.2f, []()
		{
			const EAnanseBindKind K = BindOn(Get<AActor>(TEXT("Spirit_2")));
			Check(K == EAnanseBindKind::EnemyToWorld && HasTag(Get<AActor>(TEXT("Spirit_2")), AnanseGameplayTags::State_Bound), FString::Printf(TEXT("bind a lone spirit to the post: %s"), *KindName(K)));
		});

		// --- the river: current, then the bind bridge
		Step(1.2f, []() { Place(FVector(4450.f, -600.f, 0.f), FVector(4450.f, 2000.f, 0.f)); G->SavedLoc = G->Player->GetActorLocation(); });
		Step(1.5f, []()
		{
			const float Pushed = G->Player->GetActorLocation().Y - G->SavedLoc.Y;
			Check(Pushed > 300.f, FString::Printf(TEXT("the river current sweeps Ananse downstream (%.0f cm)"), Pushed));
		});
		// Fall in mid-fight: the river throws Ananse back onto the bank he came from, a little hurt, never over the falls
		Step(1.6f, []() { Place(FVector(3800.f, 900.f, 100.f), FVector(4450.f, 900.f, 0.f)); });
		Step(2.5f, []()
		{
			G->Player->SetGodMode(false); // the river's Health cost is the point here
			G->Saved = Attr(G->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			Place(FVector(4450.f, 900.f, 0.f), FVector(4450.f, 2000.f, 0.f));
		});
		Step(0.3f, []()
		{
			const FVector At = G->Player->GetActorLocation();
			const float Lost = G->Saved - Attr(G->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			Check(At.X < 4000.f && FVector::Dist2D(At, FVector(3800.f, 900.f, 0.f)) < 300.f && At.Z > -20.f,
				FString::Printf(TEXT("swept to the falls, the river throws Ananse back onto the bank he came from (at %s)"), *At.ToCompactString()));
			Check(Lost > 0.f && Lost < 30.f && Attr(G->Player.Get(), UAnanseAttributeSet::GetHealthAttribute()) > 0.f, FString::Printf(TEXT("the river costs a little Health (%.0f), not a life"), Lost));
		});
		// At 5 Health the river still mustn't kill him: it leaves at least 1
		Step(1.6f, []() { Place(FVector(3800.f, 900.f, 100.f), FVector(4450.f, 900.f, 0.f)); });
		Step(2.5f, []()
		{
			G->Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 5.f);
			Place(FVector(4450.f, 900.f, 0.f), FVector(4450.f, 2000.f, 0.f));
		});
		Step(0.3f, []()
		{
			const float Health = Attr(G->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			Check(Health >= 1.f && G->Player->GetActorLocation().X < 4000.f, FString::Printf(TEXT("at 5 Health the river throws Ananse back alive (%.0f Health left)"), Health));
			G->Player->GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(),
				Attr(G->Player.Get(), UAnanseAttributeSet::GetMaxHealthAttribute()));
			G->Player->SetGodMode(true);
		});
		Step(0.3f, []()
		{
			Place(FVector(3700.f, 0.f, 100.f), FVector(4400.f, 0.f, 600.f));
			Check(Get<AAnanseStoryTrigger>(TEXT("Tutorial_Bridge")) != nullptr, TEXT("bridge prompt in place"));
		});
		Step(1.8f, []() // the trunk takes 1.2 s to swing down
		{
			Check(Get<AAnanseStoryTrigger>(TEXT("Tutorial_Bridge"))->HasFired(), TEXT("bridge prompt shown"));
			const EAnanseBindKind K = BindOn(Get<AActor>(TEXT("River_Bridge")));
			Check(K == EAnanseBindKind::ObjectToAnchor, FString::Printf(TEXT("bind the raised trunk to the far post: %s"), *KindName(K)));
		});
		Step(1.8f, []()
		{
			Check(Get<AAnanseBindBridge>(TEXT("River_Bridge"))->IsLowered(), TEXT("the trunk swings down into a bridge"));
			Shot(TEXT("03 The bind bridge over the Tano"));
			Place(FVector(4450.f, 0.f, 120.f), FVector(6000.f, 0.f, 100.f));
		});
		Step(0.8f, []()
		{
			const float FeetZ = G->Player->GetActorLocation().Z - 96.f;
			Check(FeetZ > -25.f, FString::Printf(TEXT("standing on the bridge over the river (feet z %.0f)"), FeetZ));
		});
		Step(0.3f, []() { Place(Get<AActor>(TEXT("Shrine_Grove"))->GetActorLocation() + FVector(0.f, 0.f, 100.f), FVector(9000.f, 0.f, 100.f)); });
		Step(0.2f, []() { Check(G->World->GetAuthGameMode<AAnanseGameMode>()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Grove")), TEXT("grove shrine is the checkpoint before Onini")); });

		// --- Onini
		Step(0.3f, []() { Place(Get<AActor>(TEXT("Story_Grove"))->GetActorLocation(), FVector(9000.f, 0.f, 100.f)); });
		Step(0.4f, []()
		{
			Check(Get<AAnanseStoryTrigger>(TEXT("Story_Grove"))->HasFired(), TEXT("grove card shown"));
			AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
			Check(O->GetPhase() == EAnanseOniniPhase::Patterns && O->bIsBoss, TEXT("Onini starts in phase 1 (patterns), with a boss bar"));
			G->Saved = Attr(O, UAnanseAttributeSet::GetHealthAttribute());
			AnanseEffects::ApplyHealthDamage(G->Player->GetAbilitySystemComponent(), O->GetAbilitySystemComponent(), 100.f);
			AnanseEffects::ApplyComposureDamage(G->Player->GetAbilitySystemComponent(), O->GetAbilitySystemComponent(), 50.f);
		});
		Step(0.3f, []()
		{
			AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
			const float Lost = G->Saved - Attr(O, UAnanseAttributeSet::GetHealthAttribute());
			Check(Lost > 0.f && Lost <= 20.f, FString::Printf(TEXT("phase 1: a 100 blow takes only %.0f Health"), Lost));
			Check(FMath::IsNearlyEqual(Attr(O, UAnanseAttributeSet::GetComposureAttribute()), O->MaxComposureValue, 0.5f), TEXT("phase 1: Composure holds"));
			// Let him fight: stand in his lunge, god mode keeps Ananse safe and counts as avoiding it
			Place(O->GetActorLocation() - FVector(420.f, 0.f, 20.f), O->GetActorLocation());
			O->bAware = true;
			if (AAnanseGhostAIController* AI = Cast<AAnanseGhostAIController>(O->GetController())) { AI->SetAIPaused(false); }
		});
		for (int32 i = 0; i < 6; ++i)
		{
			Step(2.5f, []()
			{
				AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
				if (O->GetPhase() == EAnanseOniniPhase::Patterns)
				{
					Place(O->GetActorLocation() - O->GetActorForwardVector() * -420.f, O->GetActorLocation()); // stay in front of him
				}
			});
		}
		Step(0.2f, []()
		{
			AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
			Check(O->GetPhase() == EAnanseOniniPhase::Composure, FString::Printf(TEXT("three avoided attacks start phase 2 (avoided %d)"), O->GetAvoidedAttacks()));
			if (AAnanseGhostAIController* AI = Cast<AAnanseGhostAIController>(O->GetController())) { AI->SetAIPaused(true); }
			O->CancelAttack();
			AnanseEffects::ApplyComposureDamage(G->Player->GetAbilitySystemComponent(), O->GetAbilitySystemComponent(), O->MaxComposureValue);
		});
		Step(0.5f, []()
		{
			AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
			Check(O->GetPhase() == EAnanseOniniPhase::Trick && O->IsOpenToTwist(), TEXT("broken Composure starts the trick phase"));
			// Taunt with the branch: pin the staff in its tip
			AAnansePalmBranch* B = Get<AAnansePalmBranch>(TEXT("PalmBranch"));
			Place(B->GetEnd() + FVector(500.f, -200.f, 100.f), IAnanseLockOnTarget::Execute_GetLockOnLocation(B));
		});
		Step(2.0f, []() // staff flight, then Onini's 1 s slide onto the branch
		{
			if (GBindPath)
			{
				// No taunt: a Silk Bind on reeling Onini draws him along the branch and ties him
				Check(BindOn(Get<AActor>(TEXT("Onini"))) == EAnanseBindKind::EnemyToWorld, TEXT("Silk Bind on reeling Onini goes to the palm branch"));
				return;
			}
			Check(G->Player->GetLockOnComponent()->LockOnTo(Get<AActor>(TEXT("PalmBranch"))), TEXT("lock on to the palm branch"));
			Check(G->Player->GetStaffComponent()->ThrowStaff(), TEXT("throw the staff at the branch"));
		});
		Step(2.0f, []()
		{
			if (GBindPath)
			{
				return;
			}
			AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
			const AAnanseStaffProjectile* Staff = G->Player->GetStaffComponent()->GetActiveStaff();
			Check(Staff && Staff->GetPinnedActor() == Get<AActor>(TEXT("PalmBranch")), FString::Printf(TEXT("staff pinned in the branch (%s)"), Staff ? *GetNameSafe(Staff->GetPinnedActor()) : TEXT("none")));
			Check(O->IsStretched(), TEXT("Onini stretches out along the branch"));
			Shot(TEXT("04 Onini stretched along the palm branch"));
			G->Player->GetStaffComponent()->RecallStaff();
			Check(BindOn(O) != EAnanseBindKind::None, TEXT("bind Onini"));
		});
		Step(7.0f, []() // the victory card, then the cost of the trick, then "To be continued"
		{
			AAnanseOnini* O = Get<AAnanseOnini>(TEXT("Onini"));
			Check(O->GetPhase() == EAnanseOniniPhase::Defeated && O->IsDefeated(), TEXT("Onini is bound to the palm branch - defeated"));
			Check(PC()->GetCardTitle().ToString().Contains(TEXT("Onini is bound")), FString::Printf(TEXT("victory card (\"%s\")"), *PC()->GetCardTitle().ToString()));
			Shot(TEXT("05 Onini is bound"));
		});
		Step(8.0f, []() { Check(PC()->GetCardTitle().ToString().Contains(TEXT("price of a trick")), FString::Printf(TEXT("the cost card: Ananse's good name (\"%s\")"), *PC()->GetCardTitle().ToString())); });
		Step(0.5f, []() { Check(PC()->GetCardTitle().ToString().Contains(TEXT("To be continued")), FString::Printf(TEXT("end card (\"%s\")"), *PC()->GetCardTitle().ToString())); });

		RunStep(0);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAnanseAct1TestCommand(TEXT("Ananse.Act1Test"),
	TEXT("Ananse.Act1Test [bind]: scripted walk of the Act I slice incl. the Onini trick (bind = finish Onini with a Silk Bind alone, no staff taunt). Results in the log (ACT1TEST lines)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		AnanseAct1Test::GBindPath = Args.Num() > 0 && Args[0].Equals(TEXT("bind"), ESearchCase::IgnoreCase);
		AnanseDev::PrepareScriptedTest(World);
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnanseAct1Test::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
