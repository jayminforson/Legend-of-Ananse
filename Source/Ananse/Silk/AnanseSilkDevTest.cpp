// Legend of Ananse
//
// Development-only scripted play test for Silk Pull and ownership:
//   Ananse.SilkTest
// Checks the Blueprint-free game mode and pawn, an aimed zip to an anchor, a locked zip
// across the pit, an enemy yank with Composure loss, an enemy yanked off the ledge into
// the kill volume, and a silk lever opening its gate. Results go to LogAnanse as
// SILKTEST PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseDevTools.h"
#include "AnanseComposureTuning.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameMode.h"
#include "AnanseGate.h"
#include "AnanseLockOnComponent.h"
#include "AnansePlayerCharacter.h"
#include "AnanseSilkAnchor.h"
#include "AnanseSilkLever.h"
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

namespace AnanseSilkTest
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TArray<TFunction<void()>> Steps;
		int32 Passed = 0;
		int32 Failed = 0;
		// Scratch values carried between steps
		TWeakObjectPtr<AActor> Subject;
		FVector SavedLocation = FVector::ZeroVector;
		float SavedValue = 0.f;
	};

	static TSharedPtr<FState> GState;

	static void Check(bool bOk, const FString& What)
	{
		if (bOk) { ++GState->Passed; } else { ++GState->Failed; }
		UE_LOG(LogAnanse, Display, TEXT("SILKTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	template<typename T>
	static T* FindByLabelPart(UWorld* World, const TCHAR* Part)
	{
		for (TActorIterator<T> It(World); It; ++It)
		{
#if WITH_EDITOR
			if (It->GetActorLabel().Contains(Part)) { return *It; }
#else
			if (It->GetName().Contains(Part)) { return *It; }
#endif
		}
		return nullptr;
	}

	static float Composure(AActor* Actor)
	{
		const AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Actor);
		const UAbilitySystemComponent* ASC = Enemy ? Enemy->GetAbilitySystemComponent() : nullptr;
		return ASC ? ASC->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute()) : -1.f;
	}

	/** Put Ananse at Location looking at LookAt (feet on the floor at Location.Z - 100 assumed) */
	static void PlacePlayer(const FVector& Location, const FVector& LookAt)
	{
		AAnanseCharacter* Player = GState->Player.Get();
		const FRotator Look = (LookAt - Location).Rotation();
		Player->GetLockOnComponent()->ClearLockOn();
		Player->TeleportTo(Location, FRotator(0.f, Look.Yaw, 0.f));
		if (AController* C = Player->GetController())
		{
			C->SetControlRotation(Look);
		}
	}

	/** Runs the steps in order, each after the given delay */
	static void RunStep(int32 Index, const TArray<float>& Delays)
	{
		if (!GState->Steps.IsValidIndex(Index) || !GState->World.IsValid() || !GState->Player.IsValid())
		{
			UE_LOG(LogAnanse, Display, TEXT("SILKTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
			return;
		}
		GState->Steps[Index]();
		FTimerHandle Handle;
		const float Delay = Delays.IsValidIndex(Index) ? Delays[Index] : 1.f;
		GState->World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([Index, Delays]() { RunStep(Index + 1, Delays); }), Delay, false);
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
		AAnanseCharacter* Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		GState->Player = Player;

		TArray<float> Delays;
		auto Step = [&Delays](float DelayAfter, TFunction<void()> Fn) { GState->Steps.Add(MoveTemp(Fn)); Delays.Add(DelayAfter); };

		// 0) Ownership
		Step(0.1f, [World]()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(Cast<AAnanseGameMode>(World->GetAuthGameMode()) != nullptr && World->GetAuthGameMode()->GetClass() == AAnanseGameMode::StaticClass(),
				FString::Printf(TEXT("game mode is C++ AAnanseGameMode (%s)"), *GetNameSafe(World->GetAuthGameMode() ? World->GetAuthGameMode()->GetClass() : nullptr)));
			Check(P && P->GetClass() == AAnansePlayerCharacter::StaticClass(),
				FString::Printf(TEXT("pawn is C++ AAnansePlayerCharacter (%s)"), P ? *P->GetClass()->GetName() : TEXT("none")));
			if (const AAnansePlayerCharacter* PC = Cast<AAnansePlayerCharacter>(P))
			{
				UE_LOG(LogAnanse, Display, TEXT("SILKTEST INFO: appearance = %s"), PC->IsUsingPlaceholderBody() ? TEXT("placeholder body") : TEXT("template mannequin (present locally)"));
			}
		});

		// 1) Aimed zip (no lock) to the platform anchor
		Step(0.4f, [World]()
		{
			AAnanseSilkAnchor* Anchor = FindByLabelPart<AAnanseSilkAnchor>(World, TEXT("Platform"));
			GState->Subject = Anchor;
			Check(Anchor != nullptr, TEXT("platform anchor in level"));
			if (Anchor) { PlacePlayer(FVector(0.f, 700.f, 100.f), IAnanseLockOnTarget::Execute_GetLockOnLocation(Anchor)); }
		});
		Step(1.2f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			UAnanseSilkPullComponent* Silk = P->GetSilkPullComponent();
			Check(Silk->FindAnchorInAim() == GState->Subject.Get(), TEXT("anchor found in aim cone without lock-on"));
			Check(Silk->SilkPull() == EAnanseSilkPullResult::Zip, TEXT("silk pull zips to aimed anchor"));
		});
		Step(0.1f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			AAnanseSilkAnchor* Anchor = Cast<AAnanseSilkAnchor>(GState->Subject.Get());
			const FVector Feet = P->GetActorLocation() - FVector(0.f, 0.f, 96.f);
			const float Off = Anchor ? FVector::Dist2D(Feet, Anchor->GetLandingLocation()) : 9999.f;
			Check(!P->GetSilkPullComponent()->IsZipping() && Off < 60.f && Feet.Z > 380.f,
				FString::Printf(TEXT("landed on raised platform (%.0f cm from landing point, feet z %.0f)"), Off, Feet.Z));
		});

		// 2) Locked zip across the pit to the far ledge
		Step(0.3f, [World]()
		{
			AAnanseSilkAnchor* Anchor = FindByLabelPart<AAnanseSilkAnchor>(World, TEXT("FarLedge"));
			GState->Subject = Anchor;
			if (Anchor) { PlacePlayer(FVector(800.f, -900.f, 100.f), IAnanseLockOnTarget::Execute_GetLockOnLocation(Anchor)); }
		});
		Step(1.4f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->GetLockOnComponent()->LockOnTo(GState->Subject.Get()), TEXT("locked on to far-ledge anchor"));
			Check(P->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::Zip, TEXT("silk pull zips to locked anchor"));
		});
		Step(0.1f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			const FVector Feet = P->GetActorLocation() - FVector(0.f, 0.f, 96.f);
			Check(Feet.X > 1600.f && FMath::Abs(Feet.Z) < 30.f, FString::Printf(TEXT("crossed the pit to the far ledge (feet at %s)"), *Feet.ToCompactString()));
		});

		// 3) Yank an enemy on flat ground
		Step(0.3f, [World]()
		{
			AAnanseTrainingDummy* Dummy = FindByLabelPart<AAnanseTrainingDummy>(World, TEXT("TrainingDummy_0"));
			GState->Subject = Dummy;
			PlacePlayer(FVector(-250.f, -350.f, 100.f), FVector(500.f, -350.f, 100.f));
		});
		Step(1.5f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			AActor* Dummy = GState->Subject.Get();
			GState->SavedValue = Composure(Dummy);
			GState->SavedLocation = Dummy ? Dummy->GetActorLocation() : FVector::ZeroVector;
			Check(P->GetLockOnComponent()->LockOnTo(Dummy), TEXT("locked on to TrainingDummy_0"));
			Check(P->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::YankEnemy, TEXT("silk pull yanks the enemy"));
		});
		Step(0.1f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			AActor* Dummy = GState->Subject.Get();
			const float Before = FVector::Dist2D(GState->SavedLocation, P->GetActorLocation());
			const float After = Dummy ? FVector::Dist2D(Dummy->GetActorLocation(), P->GetActorLocation()) : 0.f;
			Check(Before - After > 300.f, FString::Printf(TEXT("enemy pulled towards Ananse (%.0f -> %.0f cm)"), Before, After));
			const float Now = Composure(Dummy);
			Check(FMath::IsNearlyEqual(GState->SavedValue - Now, UAnanseComposureTuning::Get(P).SilkYank, 0.1f),
				FString::Printf(TEXT("yank Composure %.0f -> %.0f"), GState->SavedValue, Now));
		});

		// 4) Yank the ledge enemy off into the pit
		Step(0.3f, [World]()
		{
			AAnanseTrainingDummy* Dummy = FindByLabelPart<AAnanseTrainingDummy>(World, TEXT("Ledge"));
			GState->Subject = Dummy;
			Check(Dummy && !Dummy->IsDefeated(), TEXT("ledge enemy standing on the far ledge"));
			if (Dummy) { PlacePlayer(FVector(800.f, -500.f, 100.f), Dummy->GetActorLocation()); }
		});
		Step(3.0f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->GetLockOnComponent()->LockOnTo(GState->Subject.Get()), TEXT("locked on to ledge enemy"));
			Check(P->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::YankEnemy, TEXT("silk pull yanks the ledge enemy"));
		});
		Step(0.1f, []()
		{
			const AAnanseTrainingDummy* Dummy = Cast<AAnanseTrainingDummy>(GState->Subject.Get());
			Check(Dummy && Dummy->IsDefeated(), TEXT("ledge enemy pulled off into the pit and defeated"));
			Check(!GState->Player->GetLockOnComponent()->IsLockedOn(), TEXT("lock released from defeated enemy"));
		});

		// 5) Lever opens the gate
		Step(0.3f, [World]()
		{
			AAnanseSilkLever* Lever = FindByLabelPart<AAnanseSilkLever>(World, TEXT("Lever"));
			GState->Subject = Lever;
			AAnanseGate* Gate = Lever ? Lever->LinkedGate.Get() : nullptr;
			GState->SavedLocation = Gate ? Gate->GetActorLocation() : FVector::ZeroVector;
			Check(Lever && Gate && !Gate->IsOpen(), TEXT("lever and closed gate in level"));
			PlacePlayer(FVector(-1250.f, -600.f, 100.f), Lever ? Lever->GetActorLocation() : FVector::ZeroVector);
		});
		Step(1.6f, []()
		{
			AAnanseCharacter* P = GState->Player.Get();
			Check(P->GetLockOnComponent()->LockOnTo(GState->Subject.Get()), TEXT("locked on to lever"));
			Check(P->GetSilkPullComponent()->SilkPull() == EAnanseSilkPullResult::PullLever, TEXT("silk pull pulls the lever"));
		});
		Step(0.1f, []()
		{
			const AAnanseSilkLever* Lever = Cast<AAnanseSilkLever>(GState->Subject.Get());
			const AAnanseGate* Gate = Lever ? Lever->LinkedGate.Get() : nullptr;
			Check(Lever && Lever->IsPulled(), TEXT("lever reports pulled"));
			Check(Gate && Gate->IsFullyOpen() && GState->SavedLocation.Z - Gate->GetActorLocation().Z > 350.f,
				FString::Printf(TEXT("gate opened (lowered %.0f cm)"), Gate ? GState->SavedLocation.Z - Gate->GetActorLocation().Z : 0.f));
		});

		if (!Player)
		{
			Check(false, TEXT("no Ananse player character"));
			UE_LOG(LogAnanse, Display, TEXT("SILKTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
			return;
		}
		RunStep(0, Delays);
	}
}

static FAutoConsoleCommandWithWorld GAnanseSilkTestCommand(
	TEXT("Ananse.SilkTest"),
	TEXT("Scripted play test of Silk Pull (zip, enemy yank, ledge, lever) and the C++ game mode. Results in the log (SILKTEST lines)."),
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
			if (UWorld* W = WeakWorld.Get()) { AnanseSilkTest::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
