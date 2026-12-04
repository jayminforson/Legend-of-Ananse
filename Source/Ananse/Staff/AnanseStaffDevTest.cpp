// Legend of Ananse
//
// Development-only scripted play test for lock-on + staff:
//   Ananse.StaffTest
// Locks on to a training dummy, throws, checks pin + State.Pinned + Composure loss,
// checks a second throw is refused while the staff is out, recalls through a second
// dummy placed on the return path, checks the catch, then pins the staff into a world
// surface and recalls it. Results go to LogAnanse as PASS/FAIL lines.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseDevTools.h"
#include "AnanseComposureTuning.h"
#include "AnanseComposureTuning.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseGameplayTags.h"
#include "AnanseLockOnComponent.h"
#include "AnanseStaffComponent.h"
#include "AnanseStaffProjectile.h"
#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "Components/SplineComponent.h"
#include "Engine/World.h"
#include "GameFramework/Controller.h"
#include "Engine/Engine.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnanseStaffTest
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TWeakObjectPtr<AAnanseTrainingDummy> Target;
		TWeakObjectPtr<AAnanseTrainingDummy> Passer;
		float ComposureBefore = 0.f;
		float PasserComposureBefore = 0.f;
		int32 Passed = 0;
		int32 Failed = 0;
	};

	static TSharedPtr<FState> GState;

	static void Check(bool bOk, const FString& What)
	{
		if (bOk) { ++GState->Passed; } else { ++GState->Failed; }
		UE_LOG(LogAnanse, Display, TEXT("STAFFTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	static float Composure(AAnanseTrainingDummy* Dummy)
	{
		UAbilitySystemComponent* ASC = Dummy ? Dummy->GetAbilitySystemComponent() : nullptr;
		return ASC ? ASC->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute()) : -1.f;
	}

	static void After(float Seconds, TFunction<void()> Fn)
	{
		UWorld* World = GState->World.Get();
		if (!World) { return; }
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda(MoveTemp(Fn)), Seconds, false);
	}

	static void Finish()
	{
		UE_LOG(LogAnanse, Display, TEXT("STAFFTEST DONE: %d passed, %d failed"), GState->Passed, GState->Failed);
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
		Check(Player != nullptr, TEXT("player is an Ananse character"));
		if (!Player) { Finish(); return; }

		int32 DummyCount = 0;
		for (TActorIterator<AAnanseTrainingDummy> It(World); It; ++It) { ++DummyCount; }
		Check(DummyCount >= 2, FString::Printf(TEXT("%d training dummies in the level"), DummyCount));

		UAnanseLockOnComponent* LockOn = Player->GetLockOnComponent();
		UAnanseStaffComponent* Staff = Player->GetStaffComponent();

		// 1) Lock on (explicitly, whatever state lock-on was in)
		LockOn->ClearLockOn();
		LockOn->TryLockOn();
		AAnanseTrainingDummy* Target = Cast<AAnanseTrainingDummy>(LockOn->GetLockedTarget());
		GState->Target = Target;
		Check(Target != nullptr, FString::Printf(TEXT("locked on to %s"), *GetNameSafe(LockOn->GetLockedTarget())));
		if (!Target)
		{
			UE_LOG(LogAnanse, Display, TEXT("STAFFTEST INFO: player at %s"), *Player->GetActorLocation().ToCompactString());
			GEngine->Exec(World, TEXT("Ananse.LockOnDebug"));
			Finish();
			return;
		}
		GState->ComposureBefore = Composure(Target);

		// 2) Throw at the target
		Check(Staff->ThrowStaff(), TEXT("throw accepted"));
		Check(!Staff->ThrowStaff(), TEXT("second throw refused while staff is out"));

		After(1.0f, []()
		{
			AAnanseCharacter* Player = GState->Player.Get();
			AAnanseTrainingDummy* Target = GState->Target.Get();
			if (!Player || !Target) { Finish(); return; }
			UAnanseStaffComponent* Staff = Player->GetStaffComponent();
			AAnanseStaffProjectile* Proj = Staff->GetActiveStaff();

			Check(Proj && Proj->GetState() == EAnanseStaffState::Pinned && Proj->GetPinnedActor() == Target,
				FString::Printf(TEXT("staff pinned into the target (pinned to %s)"), Proj ? *GetNameSafe(Proj->GetPinnedActor()) : TEXT("none")));
			const bool bPinnedTag = Target->GetAbilitySystemComponent()->HasMatchingGameplayTag(AnanseGameplayTags::State_Pinned);
			Check(bPinnedTag, TEXT("target has State.Pinned"));
			const float Now = Composure(Target);
			Check(FMath::IsNearlyEqual(GState->ComposureBefore - Now, UAnanseComposureTuning::Get(Player).StaffPin, 0.1f),
				FString::Printf(TEXT("pin Composure %.0f -> %.0f"), GState->ComposureBefore, Now));

			// 3) Recall, with another dummy moved onto the return path
			Staff->RecallStaff();
			Check(Proj && Proj->GetState() == EAnanseStaffState::Returning, TEXT("staff returning"));

			for (TActorIterator<AAnanseTrainingDummy> It(Player->GetWorld()); It; ++It)
			{
				if (*It != Target) { GState->Passer = *It; break; }
			}
			if (AAnanseTrainingDummy* Passer = GState->Passer.Get())
			{
				const FVector Mid = Proj->GetReturnPath()->GetLocationAtDistanceAlongSpline(Proj->GetReturnPath()->GetSplineLength() * 0.5f, ESplineCoordinateSpace::World);
				Passer->SetActorLocation(Mid, false, nullptr, ETeleportType::TeleportPhysics);
				GState->PasserComposureBefore = Composure(Passer);
			}

			After(1.5f, []()
			{
				AAnanseCharacter* Player = GState->Player.Get();
				if (!Player) { Finish(); return; }
				UAnanseStaffComponent* Staff = Player->GetStaffComponent();
				Check(Staff->HasStaffInHand(), TEXT("staff caught back in hand"));
				if (AAnanseTrainingDummy* Passer = GState->Passer.Get())
				{
					const float Now = Composure(Passer);
					Check(FMath::IsNearlyEqual(GState->PasserComposureBefore - Now, UAnanseComposureTuning::Get(Player).StaffRecallPass, 0.1f),
						FString::Printf(TEXT("returning staff hit %s: Composure %.0f -> %.0f"), *Passer->GetName(), GState->PasserComposureBefore, Now));
				}

				// 4) Throw into the world: unlock and aim down at the floor ahead
				Player->GetLockOnComponent()->ClearLockOn();
				if (AController* PC = Player->GetController())
				{
					PC->SetControlRotation(FRotator(-35.f, Player->GetActorRotation().Yaw + 90.f, 0.f));
				}
				Check(Staff->ThrowStaff(), TEXT("throw at the floor accepted"));

				After(1.0f, []()
				{
					AAnanseCharacter* Player = GState->Player.Get();
					if (!Player) { Finish(); return; }
					UAnanseStaffComponent* Staff = Player->GetStaffComponent();
					AAnanseStaffProjectile* Proj = Staff->GetActiveStaff();
					const bool bWorldPin = Proj && Proj->GetState() == EAnanseStaffState::Pinned && Proj->GetPinnedActor() && !Cast<AAnanseEnemyBase>(Proj->GetPinnedActor());
					Check(bWorldPin, FString::Printf(TEXT("staff pinned into world surface %s"), Proj ? *GetNameSafe(Proj->GetPinnedActor()) : TEXT("none")));
					Staff->RecallStaff();

					After(1.5f, []()
					{
						if (AAnanseCharacter* Player = GState->Player.Get())
						{
							Check(Player->GetStaffComponent()->HasStaffInHand(), TEXT("staff caught after world pin"));
						}
						Finish();
					});
				});
			});
		});
	}
}

static FAutoConsoleCommandWithWorld GAnanseStaffTestCommand(
	TEXT("Ananse.StaffTest"),
	TEXT("Scripted play test of lock-on, staff throw, pin, Composure and recall. Results in the log (STAFFTEST lines)."),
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
				// Face forward again in case the mouse turned the camera while the window opened
				if (AController* C = InputPawn->GetController())
				{
					C->SetControlRotation(FRotator(-10.f, InputPawn->GetActorRotation().Yaw, 0.f));
				}
			}
		}
		// Give the player a moment to spawn and settle
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnanseStaffTest::Run(W); }
		}), 2.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
