// Legend of Ananse
//
// Development-only scripted play test for Slip and perfect slip:
//   Ananse.SlipTest
// Uses the attacking training dummy: an unslipped swing deals damage, a back-step slip and
// a slip through the swing both avoid damage without a perfect slip, a well-timed slip is a
// perfect slip (slow motion, attacker threaded, Composure drained), the thread makes the
// next Silk Pull free, and slip has a cooldown. Results: SLIPTEST PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseDevTools.h"
#include "AnanseComposureTuning.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseCombat.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnComponent.h"
#include "AnanseSilkPullComponent.h"
#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "EngineUtils.h"
#include "GameFramework/Controller.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnanseSlipTest
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TWeakObjectPtr<AAnanseTrainingDummy> Attacker;
		TArray<TFunction<void()>> Steps;
		TArray<float> Delays;
		int32 Passed = 0;
		int32 Failed = 0;
		float SavedHealth = 0.f;
		float SavedComposure = 0.f;
		float DilationAtResolve = 1.f;
		EAnanseAttackOutcome ResolvedOutcome = EAnanseAttackOutcome::Missed;
		FDelegateHandle ResolvedHandle;
	};

	static TSharedPtr<FState> GState;

	static void Check(bool bOk, const FString& What)
	{
		if (bOk) { ++GState->Passed; } else { ++GState->Failed; }
		UE_LOG(LogAnanse, Display, TEXT("SLIPTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	static float Attr(AActor* Actor, const FGameplayAttribute& Attribute)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor);
		const UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
		return ASC ? ASC->GetNumericAttribute(Attribute) : -1.f;
	}

	static bool HasTag(AActor* Actor, const FGameplayTag& Tag)
	{
		const IAbilitySystemInterface* ASI = Cast<IAbilitySystemInterface>(Actor);
		const UAbilitySystemComponent* ASC = ASI ? ASI->GetAbilitySystemComponent() : nullptr;
		return ASC && ASC->HasMatchingGameplayTag(Tag);
	}

	/** Stand Ananse 150 cm from the attacker, facing it */
	static void StandInFront()
	{
		AAnanseCharacter* P = GState->Player.Get();
		AAnanseTrainingDummy* D = GState->Attacker.Get();
		const FVector Spot = D->GetActorLocation() + FVector(0.f, 150.f, 0.f);
		const FRotator Look = (D->GetActorLocation() - Spot).Rotation();
		P->GetLockOnComponent()->ClearLockOn();
		P->TeleportTo(Spot, FRotator(0.f, Look.Yaw, 0.f));
		if (AController* C = P->GetController()) { C->SetControlRotation(FRotator(-10.f, Look.Yaw, 0.f)); }
		GState->SavedHealth = Attr(P, UAnanseAttributeSet::GetHealthAttribute());
		GState->SavedComposure = Attr(D, UAnanseAttributeSet::GetComposureAttribute());
		GState->ResolvedOutcome = EAnanseAttackOutcome::Missed;
		GState->DilationAtResolve = 1.f;
	}

	static void After(float Seconds, TFunction<void()> Fn)
	{
		FTimerHandle Handle;
		GState->World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(MoveTemp(Fn)), Seconds, false);
	}

	static void RunStep(int32 Index)
	{
		if (!GState->Steps.IsValidIndex(Index) || !GState->World.IsValid() || !GState->Player.IsValid() || !GState->Attacker.IsValid())
		{
			AnanseCombat::OnAttackResolved().Remove(GState->ResolvedHandle);
			UE_LOG(LogAnanse, Display, TEXT("SLIPTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
			return;
		}
		GState->Steps[Index]();
		After(GState->Delays[Index], [Index]() { RunStep(Index + 1); });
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
			if (It->bAttacks) { GState->Attacker = *It; break; }
		}
		Check(GState->Player.IsValid(), TEXT("Ananse player present"));
		Check(GState->Attacker.IsValid(), FString::Printf(TEXT("attacking dummy in level (%s)"), *GetNameSafe(GState->Attacker.Get())));
		if (!GState->Player.IsValid() || !GState->Attacker.IsValid())
		{
			UE_LOG(LogAnanse, Display, TEXT("SLIPTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
			return;
		}

		GState->ResolvedHandle = AnanseCombat::OnAttackResolved().AddLambda([](AActor* Attacker, AActor* Target, EAnanseAttackOutcome Outcome, float Dilation)
		{
			GState->ResolvedOutcome = Outcome;
			GState->DilationAtResolve = Dilation;
		});

		auto Step = [](float DelayAfter, TFunction<void()> Fn) { GState->Steps.Add(MoveTemp(Fn)); GState->Delays.Add(DelayAfter); };
		const float Telegraph = GState->Attacker->TelegraphTime;

		// Take over the dummy's timing
		Step(1.5f, []() { GState->Attacker->bAttacks = false; });

		// A) No slip: the swing hits
		Step(0.3f, []() { StandInFront(); });
		Step(Telegraph + 0.4f, []() { Check(GState->Attacker->PerformAttack(), TEXT("dummy starts a telegraphed swing")); });
		Step(0.6f, []()
		{
			const float Now = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			Check(GState->Attacker->GetLastAttackOutcome() == EAnanseAttackOutcome::Hit, FString::Printf(TEXT("no slip: outcome %s"), AnanseCombat::OutcomeName(GState->Attacker->GetLastAttackOutcome())));
			Check(FMath::IsNearlyEqual(GState->SavedHealth - Now, GState->Attacker->AttackDamage, 0.1f), FString::Printf(TEXT("no slip: Health %.0f -> %.0f"), GState->SavedHealth, Now));
		});

		// B1) Early back-step slip: out of reach, no damage, not perfect
		Step(0.3f, []() { StandInFront(); });
		Step(Telegraph - 0.3f, []() { GState->Attacker->PerformAttack(); });
		Step(0.3f + 0.6f, []() { Check(GState->Player->TrySlip(), TEXT("back-step slip 0.3 s before the swing")); });
		Step(0.6f, []()
		{
			const float Now = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			const EAnanseAttackOutcome O = GState->Attacker->GetLastAttackOutcome();
			Check(FMath::IsNearlyEqual(Now, GState->SavedHealth, 0.1f) && O != EAnanseAttackOutcome::Hit && O != EAnanseAttackOutcome::PerfectSlip,
				FString::Printf(TEXT("normal slip (back-step) avoids damage: outcome %s, Health %.0f -> %.0f"), AnanseCombat::OutcomeName(O), GState->SavedHealth, Now));
			Check(!HasTag(GState->Attacker.Get(), AnanseGameplayTags::State_Threaded), TEXT("normal slip does not thread the attacker"));
		});

		// B2) Slip into the swing 0.3 s early: still in reach but invulnerable
		Step(0.3f, []() { StandInFront(); });
		Step(Telegraph - 0.3f, []() { GState->Attacker->PerformAttack(); });
		Step(0.3f + 0.6f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			P->AddMovementInput((GState->Attacker->GetActorLocation() - P->GetActorLocation()).GetSafeNormal2D(), 1.f);
			Check(P->TrySlip(), TEXT("slip towards the dummy 0.3 s before the swing"));
		});
		Step(0.6f, []()
		{
			const float Now = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			const EAnanseAttackOutcome O = GState->Attacker->GetLastAttackOutcome();
			Check(O == EAnanseAttackOutcome::Slipped && FMath::IsNearlyEqual(Now, GState->SavedHealth, 0.1f),
				FString::Printf(TEXT("invulnerable slip through the swing: outcome %s, Health %.0f -> %.0f"), AnanseCombat::OutcomeName(O), GState->SavedHealth, Now));
		});

		// C) Perfect slip: slip 0.05 s before the swing connects
		Step(0.3f, []() { StandInFront(); });
		Step(Telegraph - 0.05f, []() { GState->Attacker->PerformAttack(); });
		Step(0.05f + 0.15f, []() { Check(GState->Player->TrySlip(), TEXT("slip 0.05 s before the swing")); });
		Step(0.5f, []()
		{
			AAnanseTrainingDummy* D = GState->Attacker.Get();
			const float Health = Attr(GState->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			const float Comp = Attr(D, UAnanseAttributeSet::GetComposureAttribute());
			Check(D->GetLastAttackOutcome() == EAnanseAttackOutcome::PerfectSlip, FString::Printf(TEXT("perfect slip: outcome %s"), AnanseCombat::OutcomeName(D->GetLastAttackOutcome())));
			Check(FMath::IsNearlyEqual(GState->DilationAtResolve, D->PerfectSlip.TimeDilation, 0.01f), FString::Printf(TEXT("perfect slip slow-mo: time dilation %.2f"), GState->DilationAtResolve));
			Check(HasTag(D, AnanseGameplayTags::State_Threaded), TEXT("attacker has State.Threaded"));
			Check(FMath::IsNearlyEqual(GState->SavedComposure - Comp, UAnanseComposureTuning::Get(D).PerfectSlip, 0.1f), FString::Printf(TEXT("perfect slip Composure %.0f -> %.0f"), GState->SavedComposure, Comp));
			Check(FMath::IsNearlyEqual(Health, GState->SavedHealth, 0.1f), TEXT("perfect slip: no damage taken"));
			Check(FMath::IsNearlyEqual(UGameplayStatics::GetGlobalTimeDilation(D), 1.f, 0.01f), TEXT("time back to normal speed after the slow-mo"));
		});

		// D) The thread makes the next Silk Pull free (no lock needed)
		Step(0.5f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			P->GetLockOnComponent()->ClearLockOn();
			Check(P->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::YankEnemy, TEXT("Silk Pull with no lock yanks the threaded attacker"));
			Check(!HasTag(GState->Attacker.Get(), AnanseGameplayTags::State_Threaded), TEXT("thread used up by the pull"));
		});

		// E) Cooldown
		Step(1.0f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			const bool bFirst = P->TrySlip();
			const bool bSecond = P->TrySlip();
			Check(bFirst && !bSecond, TEXT("slip has a cooldown (immediate second slip refused)"));
		});
		Step(0.1f, []()
		{
			Check(GState->Player->TrySlip(), TEXT("slip available again after the cooldown"));
		});

		RunStep(0);
	}
}

static FAutoConsoleCommandWithWorld GAnanseSlipTestCommand(
	TEXT("Ananse.SlipTest"),
	TEXT("Scripted play test of Slip and perfect slip against the attacking training dummy. Results in the log (SLIPTEST lines)."),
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
			if (UWorld* W = WeakWorld.Get()) { AnanseSlipTest::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
