// Legend of Ananse
//
// Development-only real-input playthrough of the Prologue:
//   Ananse.PlaythroughTest
// Plays like a person: no god mode, no teleports. It walks with movement input (what the left
// stick feeds), and every action is a PS4 button pressed through the player controller's real input
// path (Square attack, Circle slip, Triangle Twist, R2/R1 staff, L1 Silk Pull, R3 lock-on). It fights
// the ghosts (slipping telegraphed attacks, Twisting broken enemies), zips up the ledge, pulls the
// lever, beats the Grave-Keeper, survives the gauntlet and climbs the silk thread, taking a
// screenshot with the HUD at every section. Results: PLAYTEST lines.

#include "CoreMinimal.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/App.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseEnemyBase.h"
#include "AnanseGA_Twist.h"
#include "AnanseGameMode.h"
#include "AnanseGate.h"
#include "AnanseLockOnComponent.h"
#include "AnansePlayerController.h"
#include "AnanseSilkPullComponent.h"
#include "AnanseStaffComponent.h"
#include "AnanseStoryTrigger.h"
#include "AnanseWaveSpawner.h"
#include "AnanseTrainingDummy.h"
#include "AnanseHungryGhost.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "TimerManager.h"

namespace AnansePlaythrough
{
	enum class EKind : uint8 { Walk, Fight, FightWaves, PressUntil, WaitFor, Shot };

	struct FStep
	{
		EKind Kind = EKind::Walk;
		FString Name;
		FVector Target = FVector::ZeroVector;    // Walk: where to; Fight: centre
		float Radius = 150.f;                    // Walk: tolerance; Fight: radius
		float Timeout = 30.f;
		FKey Key;                                // PressUntil
		TFunction<bool()> Done;                  // PressUntil / WaitFor
	};

	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TMap<FString, TWeakObjectPtr<AActor>> Actors;
		TArray<FStep> Steps;
		int32 Index = 0;
		float StepTime = 0.f;
		float ClearFor = 0.f;
		float LastAttack = -10.f, LastThrow = -10.f, LastPress = -10.f;
		bool bThrown = false;
		float Clock = 0.f;
		TMap<TWeakObjectPtr<AAnanseEnemyBase>, float> TelegraphStart;
		TSet<TWeakObjectPtr<AAnanseEnemyBase>> Slipped;
		TArray<FKey> ToRelease;
		int32 Passed = 0, Failed = 0, Deaths = 0, Slips = 0, Twists = 0, Shots = 0;
		bool bWasDead = false;
		FTimerHandle Tick;
		// The bot thinks at 30 Hz but holds the stick every frame (input is consumed per frame)
		FVector MoveDir = FVector::ZeroVector;
		bool bMove = false;
		FDelegateHandle PreTick;
	};
	static TSharedPtr<FState> G;

	static void Report(bool bOk, const FString& What)
	{
		bOk ? ++G->Passed : ++G->Failed;
		UE_LOG(LogAnanse, Display, TEXT("PLAYTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}
	template<typename T> static T* Get(const TCHAR* L) { return Cast<T>(G->Actors.FindRef(L).Get()); }
	static APlayerController* PC() { return Cast<APlayerController>(G->Player->GetController()); }

	/** Press a button through the real input path; released on the next tick */
	static void Press(const FKey& Key)
	{
		PC()->InputKey(FInputKeyParams(Key, IE_Pressed, 1.0, true));
		if (Key.IsAxis1D())
		{
			PC()->InputKey(FInputKeyParams(Key, 1.0, 0.016f, 1, true));
		}
		G->ToRelease.Add(Key);
	}

	static void Face(const FVector& Where)
	{
		const FRotator Look = (Where - G->Player->GetActorLocation()).Rotation();
		PC()->SetControlRotation(FRotator(FMath::Clamp(Look.Pitch, -40.f, 40.f) - 8.f, Look.Yaw, 0.f));
	}

	static void MoveToward(const FVector& Where)
	{
		FVector Dir = Where - G->Player->GetActorLocation();
		Dir.Z = 0.f;
		G->MoveDir = Dir.GetSafeNormal();
		G->bMove = true;
	}

	/** Live enemies in the area (training posts don't count), plus any ghost already after Ananse nearby */
	static TArray<AAnanseEnemyBase*> EnemiesNear(const FVector& Centre, float Radius, bool bOnlyHunting = false)
	{
		TArray<AAnanseEnemyBase*> Out;
		const FVector Here = G->Player->GetActorLocation();
		for (TActorIterator<AAnanseEnemyBase> It(G->World.Get()); It; ++It)
		{
			if (It->IsDefeated() || Cast<AAnanseTrainingDummy>(*It))
			{
				continue;
			}
			const AAnanseHungryGhost* Ghost = Cast<AAnanseHungryGhost>(*It);
			const bool bHunting = (Ghost && Ghost->bAware) || It->IsAttacking();
			const bool bInArea = FVector::Dist2D(It->GetActorLocation(), Centre) <= Radius;
			const bool bOnMe = bHunting && FVector::Dist2D(It->GetActorLocation(), Here) <= 900.f;
			if ((bInArea && (!bOnlyHunting || bHunting)) || bOnMe)
			{
				Out.Add(*It);
			}
		}
		return Out;
	}

	/** One frame of fighting like a careful player */
	static void FightTick(const TArray<AAnanseEnemyBase*>& Enemies)
	{
		AAnanseCharacter* P = G->Player.Get();
		const FVector Here = P->GetActorLocation();

		// Slip anything about to land
		for (AAnanseEnemyBase* E : Enemies)
		{
			const TWeakObjectPtr<AAnanseEnemyBase> Key(E);
			if (E->GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph)
			{
				if (!G->TelegraphStart.Contains(Key)) { G->TelegraphStart.Add(Key, G->Clock); G->Slipped.Remove(Key); }
				const bool bClose = FVector::Dist2D(E->GetActorLocation(), Here) < E->AttackReach + 120.f;
				if (bClose && !G->Slipped.Contains(Key) && G->Clock - G->TelegraphStart[Key] >= E->TelegraphTime - 0.14f)
				{
					Face(E->GetActorLocation());
					Press(EKeys::Gamepad_FaceButton_Right); // Circle: slip (back-step)
					G->Slipped.Add(Key);
					G->Slips++;
					return;
				}
			}
			else
			{
				G->TelegraphStart.Remove(Key);
			}
		}

		AAnanseEnemyBase* Target = nullptr;
		float Best = TNumericLimits<float>::Max();
		for (AAnanseEnemyBase* E : Enemies)
		{
			const float D = FVector::Dist2D(E->GetActorLocation(), Here);
			if (!E->IsHeldAsShield() && D < Best) { Best = D; Target = E; }
		}
		if (!Target)
		{
			return;
		}
		// Lock on with R3 when not locked
		if (!P->GetLockOnComponent()->IsLockedOn() && G->Clock - G->LastPress > 1.0f)
		{
			Face(Target->GetActorLocation());
			Press(EKeys::Gamepad_RightThumbstick);
			G->LastPress = G->Clock;
		}
		// Twist anything broken in reach
		if (AAnanseEnemyBase* Broken = UAnanseGA_Twist::FindTwistTarget(P))
		{
			Face(Broken->GetActorLocation());
			Press(EKeys::Gamepad_FaceButton_Top); // Triangle
			G->Twists++;
			return;
		}
		// Staff: throw from range, recall after a second
		UAnanseStaffComponent* Staff = P->GetStaffComponent();
		if (G->bThrown && G->Clock - G->LastThrow > 1.0f)
		{
			Press(EKeys::Gamepad_RightShoulder); // R1 recall
			G->bThrown = false;
		}
		if (Staff->HasStaffInHand() && Best > 450.f && Best < 1500.f && G->Clock - G->LastThrow > 3.0f)
		{
			Face(Target->GetActorLocation());
			Press(EKeys::Gamepad_RightTrigger); // R2 throw
			G->LastThrow = G->Clock;
			G->bThrown = true;
			return;
		}
		if (Best > 160.f)
		{
			MoveToward(Target->GetActorLocation());
		}
		else if (G->Clock - G->LastAttack > 0.32f && Staff->HasStaffInHand())
		{
			Face(Target->GetActorLocation());
			Press(EKeys::Gamepad_FaceButton_Left); // Square
			G->LastAttack = G->Clock;
		}
	}

	static void NextStep(const FString& Result, bool bOk)
	{
		Report(bOk, FString::Printf(TEXT("%s (%.1f s) %s"), *G->Steps[G->Index].Name, G->StepTime, *Result));
		G->Index++;
		G->StepTime = 0.f;
		G->ClearFor = 0.f;
	}

	static void Tick()
	{
		UWorld* World = G->World.Get();
		AAnanseCharacter* P = G->Player.Get();
		if (!World || !P)
		{
			return;
		}
		constexpr float Dt = 1.f / 30.f;
		G->bMove = false; // re-set below by any step still walking
		if (FMath::Fmod(G->Clock, 3.f) < Dt)
		{
			const UCharacterMovementComponent* Move = P->GetCharacterMovement();
			UE_LOG(LogAnanse, Display, TEXT("PLAYTEST MOVE: at %s speed %.0f (max %.0f) mode %d fps %.0f dilation %.2f accel %.0f montage %d rootmotion %d mode %d ignoremove %d"), *P->GetActorLocation().ToCompactString(),
				P->GetVelocity().Size2D(), Move->GetMaxSpeed(), (int32)Move->MovementMode, 1.f / FMath::Max(0.001f, FApp::GetDeltaTime()), World->GetWorldSettings()->GetEffectiveTimeDilation(), Move->GetCurrentAcceleration().Size(),
				P->GetMesh()->GetAnimInstance() ? (int32)P->GetMesh()->GetAnimInstance()->IsAnyMontagePlaying() : -1, (int32)P->HasAnyRootMotion(),
				P->GetMesh()->GetAnimInstance() ? (int32)P->GetMesh()->GetAnimInstance()->RootMotionMode.GetValue() : -1, P->GetController() ? (int32)P->GetController()->IsMoveInputIgnored() : -1);
		}
		G->Clock += Dt;
		G->StepTime += Dt;
		for (const FKey& K : G->ToRelease)
		{
			if (K.IsAxis1D()) { PC()->InputKey(FInputKeyParams(K, 0.0, 0.016f, 1, true)); }
			PC()->InputKey(FInputKeyParams(K, IE_Released, 0.0, true));
		}
		G->ToRelease.Reset();

		// Deaths: note them and carry on from the checkpoint like a player would
		const bool bDead = World->GetAuthGameMode<AAnanseGameMode>()->IsHandlingDeath();
		if (bDead && !G->bWasDead)
		{
			G->Deaths++;
			UE_LOG(LogAnanse, Display, TEXT("PLAYTEST INFO: Ananse died during '%s' (death %d)"), *G->Steps[FMath::Min(G->Index, G->Steps.Num() - 1)].Name, G->Deaths);
		}
		G->bWasDead = bDead;
		if (bDead)
		{
			return;
		}

		if (!G->Steps.IsValidIndex(G->Index))
		{
			World->GetTimerManager().ClearTimer(G->Tick);
			FWorldDelegates::OnWorldPreActorTick.Remove(G->PreTick);
			G->bMove = false;
			UE_LOG(LogAnanse, Display, TEXT("PLAYTEST DONE: %d passed, %d failed; %d deaths, %d slips, %d Twists, %d screenshots"), G->Passed, G->Failed, G->Deaths, G->Slips, G->Twists, G->Shots);
			return;
		}
		FStep& S = G->Steps[G->Index];
		if (G->StepTime > S.Timeout)
		{
			for (TActorIterator<AAnanseEnemyBase> It(World); It; ++It)
			{
				if (!It->IsDefeated() && FVector::Dist2D(It->GetActorLocation(), P->GetActorLocation()) < 2500.f)
				{
					UE_LOG(LogAnanse, Display, TEXT("PLAYTEST INFO: still up: %s at %s (Health %.0f, Composure %.0f)"), *It->GetName(), *It->GetActorLocation().ToCompactString(),
						It->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute()), It->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute()));
				}
			}
			NextStep(FString::Printf(TEXT("TIMED OUT at %s"), *P->GetActorLocation().ToCompactString()), false);
			return;
		}

		switch (S.Kind)
		{
		case EKind::Shot:
			PC()->ConsoleCommand(TEXT("shot showui"), true);
			G->Shots++;
			UE_LOG(LogAnanse, Display, TEXT("PLAYTEST SHOT %d: %s"), G->Shots, *S.Name);
			NextStep(TEXT("screenshot"), true);
			break;
		case EKind::Walk:
		{
			// Fight anything that gets in the way
			const TArray<AAnanseEnemyBase*> Threats = EnemiesNear(P->GetActorLocation(), 500.f, true);
			if (Threats.Num() > 0) { FightTick(Threats); break; }
			if (P->GetLockOnComponent()->IsLockedOn() && G->Clock - G->LastPress > 1.0f) { Press(EKeys::Gamepad_RightThumbstick); G->LastPress = G->Clock; } // R3 again: release
			Face(S.Target + FVector(0.f, 0.f, 50.f));
			MoveToward(S.Target);
			if (FVector::Dist2D(P->GetActorLocation(), S.Target) < S.Radius) { NextStep(TEXT("reached"), true); }
			break;
		}
		case EKind::Fight:
		{
			const TArray<AAnanseEnemyBase*> Enemies = EnemiesNear(S.Target, S.Radius);
			if (Enemies.Num() > 0) { G->ClearFor = 0.f; FightTick(Enemies); }
			else if ((G->ClearFor += Dt) > 1.5f) { NextStep(TEXT("all enemies down"), true); }
			break;
		}
		case EKind::FightWaves:
		{
			AAnanseWaveSpawner* Waves = Get<AAnanseWaveSpawner>(TEXT("Gauntlet_Waves"));
			TArray<AAnanseEnemyBase*> Enemies;
			for (const TWeakObjectPtr<AAnanseEnemyBase>& E : Waves->GetAliveEnemies()) { if (E.IsValid() && !E->IsDefeated()) { Enemies.Add(E.Get()); } }
			if (Enemies.Num() > 0) { FightTick(Enemies); }
			else if (Waves->IsCleared()) { NextStep(TEXT("both waves cleared"), true); }
			else { MoveToward(S.Target); }
			break;
		}
		case EKind::PressUntil:
			if (S.Done && S.Done()) { NextStep(TEXT("done"), true); break; }
			if (G->StepTime - G->LastPress > 1.5f || G->LastPress > G->StepTime)
			{
				Face(S.Target);
				Press(S.Key);
				G->LastPress = G->StepTime;
			}
			break;
		case EKind::WaitFor:
			if (S.Done && S.Done()) { NextStep(TEXT("done"), true); }
			break;
		}
	}

	static void Run(UWorld* World)
	{
		if (G.IsValid())
		{
			FWorldDelegates::OnWorldPreActorTick.Remove(G->PreTick);
		}
		G = MakeShared<FState>();
		G->World = World;
		G->PreTick = FWorldDelegates::OnWorldPreActorTick.AddLambda([](UWorld* W, ELevelTick, float)
		{
			if (G.IsValid() && G->bMove && W == G->World.Get() && G->Player.IsValid())
			{
				G->Player->AddMovementInput(G->MoveDir, 1.f);
			}
		});
		G->Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		for (TActorIterator<AActor> It(World); It; ++It)
		{
#if WITH_EDITOR
			G->Actors.Add(It->GetActorLabel(), *It);
#endif
		}
		auto Walk = [](const TCHAR* Name, FVector To, float Tol = 150.f, float Timeout = 30.f) { FStep S; S.Kind = EKind::Walk; S.Name = Name; S.Target = To; S.Radius = Tol; S.Timeout = Timeout; G->Steps.Add(S); };
		auto Fight = [](const TCHAR* Name, FVector Centre, float Radius, float Timeout) { FStep S; S.Kind = EKind::Fight; S.Name = Name; S.Target = Centre; S.Radius = Radius; S.Timeout = Timeout; G->Steps.Add(S); };
		auto Shot = [](const TCHAR* Name) { FStep S; S.Kind = EKind::Shot; S.Name = Name; G->Steps.Add(S); };
		auto PressUntil = [](const TCHAR* Name, FKey Key, FVector Look, TFunction<bool()> Done, float Timeout = 12.f) { FStep S; S.Kind = EKind::PressUntil; S.Name = Name; S.Key = Key; S.Target = Look; S.Done = MoveTemp(Done); S.Timeout = Timeout; G->Steps.Add(S); };
		auto WaitFor = [](const TCHAR* Name, TFunction<bool()> Done, float Timeout = 10.f) { FStep S; S.Kind = EKind::WaitFor; S.Name = Name; S.Done = MoveTemp(Done); S.Timeout = Timeout; G->Steps.Add(S); };
		auto FeetZ = []() { return G->Player->GetActorLocation().Z - 96.f; };

		Shot(TEXT("01 The Village (start)"));
		Walk(TEXT("village: past the tutorials"), FVector(1150.f, -320.f, 0.f));
		Walk(TEXT("village: to the way out"), FVector(2600.f, -250.f, 0.f));
		WaitFor(TEXT("village shrine lit on the way past"), []() { return G->World->GetAuthGameMode<AAnanseGameMode>()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Village")); }, 3.f);
		Walk(TEXT("into the path"), FVector(3400.f, 0.f, 0.f), 350.f);
		Shot(TEXT("02 Path to the Funeral Ground"));
		Fight(TEXT("path: first ghost fight"), FVector(4000.f, 0.f, 0.f), 900.f, 90.f);
		Walk(TEXT("path: on"), FVector(4700.f, 0.f, 0.f));
		Fight(TEXT("path: second ghost fight"), FVector(5100.f, 0.f, 0.f), 900.f, 90.f);
		Walk(TEXT("path: to the shut gate"), FVector(5550.f, -150.f, 0.f), 120.f);
		Shot(TEXT("03 The puzzle: gate, ledge, anchor"));
		PressUntil(TEXT("puzzle: L1 zips up to the ledge"), EKeys::Gamepad_LeftShoulder, FVector(5900.f, 180.f, 1050.f),
			[FeetZ]() { return !G->Player->GetSilkPullComponent()->IsZipping() && FeetZ() > 470.f; });
		PressUntil(TEXT("puzzle: L1 pulls the lever"), EKeys::Gamepad_LeftShoulder, FVector(5900.f, 500.f, 600.f),
			[]() { return Get<AAnanseGate>(TEXT("Path_Gate"))->IsOpen(); });
		Shot(TEXT("04 Lever pulled, gate opening"));
		Walk(TEXT("down off the ledge"), FVector(6300.f, 320.f, 0.f), 120.f);
		Walk(TEXT("through the opened gate"), FVector(6950.f, 0.f, 0.f));
		Walk(TEXT("into the Grave-Keeper's yard"), FVector(7500.f, 0.f, 0.f), 400.f);
		Shot(TEXT("05 The Grave-Keeper"));
		Fight(TEXT("Grave-Keeper fight"), FVector(8200.f, 0.f, 0.f), 1300.f, 240.f);
		WaitFor(TEXT("yard gate opens"), []() { return Get<AAnanseGate>(TEXT("Wraith_Gate"))->IsOpen(); });
		Walk(TEXT("through to the funeral ground"), FVector(9450.f, 0.f, 0.f));
		Walk(TEXT("into the gauntlet"), FVector(10000.f, 300.f, 0.f));
		Shot(TEXT("06 The Funeral Ground gauntlet"));
		{ FStep S; S.Kind = EKind::FightWaves; S.Name = TEXT("gauntlet: both waves"); S.Target = FVector(10600.f, 300.f, 0.f); S.Timeout = 240.f; G->Steps.Add(S); }
		WaitFor(TEXT("gauntlet gate opens"), []() { return Get<AAnanseGate>(TEXT("Gauntlet_Gate"))->IsOpen(); });
		Walk(TEXT("to the herald"), FVector(12850.f, 400.f, 0.f));
		Shot(TEXT("07 Owuo's herald takes Ntikuma"));
		Walk(TEXT("to the foot of the silk thread"), FVector(13080.f, 400.f, 0.f), 120.f);
		for (int32 i = 0; i < 4; ++i)
		{
			const FString Label = FString::Printf(TEXT("climb: L1 zips to tower %d"), i + 1);
			const float Tops[] = { 500.f, 1000.f, 1500.f, 2000.f };
			const float Top = Tops[i];
			const FVector Look(13280.f + i * 500.f, 400.f, Top + 500.f);
			{ FStep S; S.Kind = EKind::PressUntil; S.Name = Label; S.Key = EKeys::Gamepad_LeftShoulder; S.Target = Look; S.Timeout = 12.f;
			  S.Done = [Top]() { return !G->Player->GetSilkPullComponent()->IsZipping() && G->Player->GetActorLocation().Z - 96.f > Top - 30.f; }; G->Steps.Add(S); }
			if (i == 1) { Shot(TEXT("08 The silk climb")); }
		}
		// The Prologue ends on the Sky Court card, which then travels on to Act I (or the demo end card on its own)
		WaitFor(TEXT("end card"), []() { const FString T = Cast<AAnansePlayerController>(PC())->GetCardTitle().ToString(); return T.Contains(TEXT("End of the Prologue")) || T.Contains(TEXT("Gate of the Sky Court")); }, 12.f);
		Shot(TEXT("09 End of the Prologue"));

		World->GetTimerManager().SetTimer(G->Tick, FTimerDelegate::CreateStatic(&Tick), 1.f / 30.f, true);
	}
}

static FAutoConsoleCommandWithWorld GAnansePlaythroughCommand(TEXT("Ananse.PlaythroughTest"),
	TEXT("Plays the whole Prologue with real button input, no god mode and no teleports. Results: PLAYTEST lines; screenshots with the HUD."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnansePlaythrough::Run(W); }
		}), 3.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
