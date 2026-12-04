// Legend of Ananse
//
// Development-only scripted play test for the Composure model and Twist:
//   Ananse.TwistTest
// Light 3-hit combo (Health + small Composure), combo reset, Composure regen after the
// delay, and the three Twist outcomes: fling into another enemy, throw into the pit
// hazard, and hold as a shield that absorbs an attack. Checks Odomankoma's Wake.
// Results: TWISTTEST PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseDevTools.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseCombat.h"
#include "AnanseComposureTuning.h"
#include "AnanseGA_Twist.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnComponent.h"
#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnanseTwistTest
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TMap<FString, TWeakObjectPtr<AAnanseTrainingDummy>> Dummies;
		TArray<TFunction<void()>> Steps;
		TArray<float> Delays;
		int32 Passed = 0;
		int32 Failed = 0;
		float A = 0.f, B = 0.f, C = 0.f;
	};

	static TSharedPtr<FState> GState;

	static void Check(bool bOk, const FString& What)
	{
		if (bOk) { ++GState->Passed; } else { ++GState->Failed; }
		UE_LOG(LogAnanse, Display, TEXT("TWISTTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	static AAnanseTrainingDummy* Dummy(const TCHAR* Label) { return GState->Dummies.FindRef(Label).Get(); }

	static float Attr(AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor);
		const UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
		return ASC ? ASC->GetNumericAttribute(Attribute) : -1.f;
	}
	static float Composure(AActor* A) { return Attr(A, UAnanseAttributeSet::GetComposureAttribute()); }
	static float Health(AActor* A) { return Attr(A, UAnanseAttributeSet::GetHealthAttribute()); }
	static float Wake() { return Attr(GState->Player.Get(), UAnanseAttributeSet::GetWakeAttribute()); }

	static bool HasTag(AActor* Actor, const FGameplayTag& Tag)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor);
		const UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
		return ASC && ASC->HasMatchingGameplayTag(Tag);
	}

	static void Break(AAnanseTrainingDummy* D)
	{
		D->GetAbilitySystemComponent()->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), 0.f);
	}

	static void Place(const FVector& Location, const FVector& LookAt)
	{
		AAnanseCharacter* P = GState->Player.Get();
		const FRotator Look = (LookAt - Location).Rotation();
		P->GetLockOnComponent()->ClearLockOn();
		P->TeleportTo(Location, FRotator(0.f, Look.Yaw, 0.f));
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(-10.f, Look.Yaw, 0.f)); }
	}

	static FString TwistName(uint8 Outcome) { return UEnum::GetValueAsString(static_cast<EAnanseTwistOutcome>(Outcome)); }

	static void RunStep(int32 Index)
	{
		if (!GState->Steps.IsValidIndex(Index) || !GState->World.IsValid() || !GState->Player.IsValid())
		{
			UE_LOG(LogAnanse, Display, TEXT("TWISTTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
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

		// Scripted run: ignore real keyboard/mouse/gamepad input so stray presses can't interfere
		if (AAnanseCharacter* InputPawn = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
		{
			if (APlayerController* PC = Cast<APlayerController>(InputPawn->GetController()))
			{
				InputPawn->DisableInput(PC);
			}
		}
		GState->Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		for (TActorIterator<AAnanseTrainingDummy> It(World); It; ++It)
		{
#if WITH_EDITOR
			GState->Dummies.Add(It->GetActorLabel(), *It);
#endif
		}
		const bool bReady = GState->Player.IsValid() && Dummy(TEXT("TrainingDummy_0")) && Dummy(TEXT("TrainingDummy_1")) && Dummy(TEXT("TrainingDummy_2"))
			&& Dummy(TEXT("TrainingDummy_Ledge")) && Dummy(TEXT("TrainingDummy_Attacker"));
		Check(bReady, TEXT("player and the five test dummies present"));
		if (!bReady)
		{
			UE_LOG(LogAnanse, Display, TEXT("TWISTTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
			return;
		}

		auto Step = [](float DelayAfter, TFunction<void()> Fn) { GState->Steps.Add(MoveTemp(Fn)); GState->Delays.Add(DelayAfter); };

		// Take over the attacker's timing
		Step(1.5f, []() { Dummy(TEXT("TrainingDummy_Attacker"))->bAttacks = false; });

		// A) Light 3-hit combo on TrainingDummy_0
		Step(0.3f, []()
		{
			AAnanseTrainingDummy* D = Dummy(TEXT("TrainingDummy_0"));
			Place(D->GetActorLocation() - FVector(120.f, 0.f, 0.f), D->GetActorLocation());
			GState->A = Health(D);
			GState->B = Composure(D);
		});
		Step(0.35f, []() { AAnanseCharacter* P = GState->Player.Get(); Check(P->TryLightAttack() && P->MeleeComboIndex == 0 && P->LastMeleeHits == 1, TEXT("combo hit 1 lands")); });
		Step(0.35f, []() { AAnanseCharacter* P = GState->Player.Get(); Check(P->TryLightAttack() && P->MeleeComboIndex == 1 && P->LastMeleeHits == 1, TEXT("combo hit 2 lands")); });
		Step(0.1f, []() { AAnanseCharacter* P = GState->Player.Get(); Check(P->TryLightAttack() && P->MeleeComboIndex == 2 && P->LastMeleeHits == 1, TEXT("combo hit 3 (finisher) lands")); });
		Step(1.6f, []()
		{
			AAnanseTrainingDummy* D = Dummy(TEXT("TrainingDummy_0"));
			const UAnanseComposureTuning& T = UAnanseComposureTuning::Get(D);
			const float ExpH = T.GetMeleeHealth(0) + T.GetMeleeHealth(1) + T.GetMeleeHealth(2);
			const float ExpC = T.GetMeleeComposure(0) + T.GetMeleeComposure(1) + T.GetMeleeComposure(2);
			Check(FMath::IsNearlyEqual(GState->A - Health(D), ExpH, 0.1f), FString::Printf(TEXT("combo Health %.0f -> %.0f (plain damage is light)"), GState->A, Health(D)));
			Check(FMath::IsNearlyEqual(GState->B - Composure(D), ExpC, 0.1f), FString::Printf(TEXT("combo Composure %.0f -> %.0f (plain hits drain little)"), GState->B, Composure(D)));
		});
		Step(0.1f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			// The finisher knocks the dummy back: step up to it again
			AAnanseTrainingDummy* D = Dummy(TEXT("TrainingDummy_0"));
			Place(D->GetActorLocation() - FVector(120.f, 0.f, 0.f), D->GetActorLocation());
			Check(P->TryLightAttack() && P->MeleeComboIndex == 0 && P->LastMeleeHits == 1, TEXT("combo restarts after a pause"));
			GState->C = Composure(Dummy(TEXT("TrainingDummy_0")));
		});

		// B) Regen: nothing before the delay, recovery after it
		Step(1.5f, []() {});
		Step(3.0f, []()
		{
			const float Now = Composure(Dummy(TEXT("TrainingDummy_0")));
			Check(FMath::IsNearlyEqual(Now, GState->C, 0.1f), FString::Printf(TEXT("no regen within the delay (%.0f after 1.5 s)"), Now));
		});
		Step(0.1f, []()
		{
			const float Now = Composure(Dummy(TEXT("TrainingDummy_0")));
			Check(Now > GState->C + 5.f, FString::Printf(TEXT("Composure regenerates after the delay (%.0f -> %.0f)"), GState->C, Now));
		});

		// C) Twist: fling TrainingDummy_0 into TrainingDummy_1
		Step(0.2f, []()
		{
			AAnanseTrainingDummy* D0 = Dummy(TEXT("TrainingDummy_0"));
			Place(D0->GetActorLocation() - FVector(120.f, 0.f, 0.f), D0->GetActorLocation());
			Break(D0);
			GState->A = Composure(Dummy(TEXT("TrainingDummy_1")));
			GState->B = Wake();
			Check(D0->IsOpenToTwist(), TEXT("TrainingDummy_0 broken (State.Composure.Broken)"));
		});
		Step(1.0f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->TryTwist(), TEXT("Twist on broken TrainingDummy_0"));
			Check(P->LastTwistOutcome == (uint8)EAnanseTwistOutcome::Fling, FString::Printf(TEXT("outcome with an enemy nearby: %s"), *TwistName(P->LastTwistOutcome)));
		});
		Step(0.1f, []()
		{
			AAnanseTrainingDummy* D1 = Dummy(TEXT("TrainingDummy_1"));
			const float Hit = UAnanseComposureTuning::Get(D1).TwistFlingImpact;
			Check(FMath::IsNearlyEqual(GState->A - Composure(D1), Hit, 0.1f), FString::Printf(TEXT("fling target Composure %.0f -> %.0f"), GState->A, Composure(D1)));
			Check(HasTag(D1, AnanseGameplayTags::State_Staggered), TEXT("fling target staggered"));
			Check(FMath::IsNearlyEqual(Wake() - GState->B, UAnanseComposureTuning::Get(D1).TwistWakeGain, 0.1f), FString::Printf(TEXT("Odomankoma's Wake %.0f -> %.0f"), GState->B, Wake()));
		});

		// D) Twist: throw the ledge dummy into the pit
		Step(1.0f, []()
		{
			AAnanseTrainingDummy* L = Dummy(TEXT("TrainingDummy_Ledge"));
			Place(L->GetActorLocation() + FVector(250.f, 0.f, 0.f), L->GetActorLocation());
			Break(L);
			GState->B = Wake();
		});
		Step(2.5f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->TryTwist(), TEXT("Twist on broken ledge dummy"));
			Check(P->LastTwistOutcome == (uint8)EAnanseTwistOutcome::Hazard, FString::Printf(TEXT("outcome next to the pit: %s"), *TwistName(P->LastTwistOutcome)));
		});
		Step(0.1f, []()
		{
			Check(Dummy(TEXT("TrainingDummy_Ledge"))->IsDefeated(), TEXT("ledge dummy thrown into the pit and defeated"));
			Check(Wake() > GState->B, FString::Printf(TEXT("Odomankoma's Wake rises again (%.0f)"), Wake()));
		});

		// E) Twist: shield, then an attack is absorbed
		Step(0.3f, []()
		{
			AAnanseTrainingDummy* D2 = Dummy(TEXT("TrainingDummy_2"));
			D2->SetActorLocation(FVector(-500.f, -550.f, 100.f), false, nullptr, ETeleportType::TeleportPhysics);
			Place(FVector(-500.f, -780.f, 100.f), D2->GetActorLocation());
			Break(D2);
		});
		Step(1.0f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			AAnanseTrainingDummy* D2 = Dummy(TEXT("TrainingDummy_2"));
			Check(P->TryTwist(), TEXT("Twist on broken TrainingDummy_2 with nothing around"));
			Check(P->LastTwistOutcome == (uint8)EAnanseTwistOutcome::Shield, FString::Printf(TEXT("outcome alone: %s"), *TwistName(P->LastTwistOutcome)));
			Check(D2->IsHeldAsShield() && P->GetTwistShield() == D2, TEXT("TrainingDummy_2 tied to Ananse's front"));
			Check(!P->TryTwist(), TEXT("no second Twist while holding a shield"));
			GState->A = Health(P);
			AAnanseTrainingDummy* Attacker = Dummy(TEXT("TrainingDummy_Attacker"));
			Attacker->AttackReach = 500.f;
			Check(Attacker->PerformAttack(), TEXT("attacker swings at Ananse"));
		});
		Step(Dummy(TEXT("TrainingDummy_Attacker"))->TelegraphTime + 0.5f, []() {});
		Step(0.1f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			AAnanseTrainingDummy* D2 = Dummy(TEXT("TrainingDummy_2"));
			const EAnanseAttackOutcome O = Dummy(TEXT("TrainingDummy_Attacker"))->GetLastAttackOutcome();
			Check(O == EAnanseAttackOutcome::Shielded, FString::Printf(TEXT("attack outcome %s"), AnanseCombat::OutcomeName(O)));
			Check(FMath::IsNearlyEqual(Health(P), GState->A, 0.1f), FString::Printf(TEXT("Ananse took no damage (Health %.0f)"), Health(P)));
			Check(!D2->IsHeldAsShield() && P->GetTwistShield() == nullptr, TEXT("shield released after absorbing the hit"));
			Check(FMath::IsNearlyEqual(Wake(), 75.f, 0.1f), FString::Printf(TEXT("Wake after three Twists: %.0f"), Wake()));
		});

		// F) Nothing broken nearby: no Twist
		Step(1.2f, []() {});
		Step(0.1f, []() { Check(!GState->Player->TryTwist(), TEXT("Twist refused with no broken enemy in reach")); });

		RunStep(0);
	}
}

static FAutoConsoleCommandWithWorld GAnanseTwistTestCommand(
	TEXT("Ananse.TwistTest"),
	TEXT("Scripted play test of the light combo, Composure regen and the three Twist outcomes. Results in the log (TWISTTEST lines)."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		// Only the test drives the game: no real input, ghosts frozen
		AnanseDev::PrepareScriptedTest(World);
		// Stop real input straight away so mouse movement while the window opens can't turn the camera
		if (AAnanseCharacter* InputPawn = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
		{
			if (APlayerController* PC = Cast<APlayerController>(InputPawn->GetController()))
			{
				InputPawn->DisableInput(PC);
			}
		}
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnanseTwistTest::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
