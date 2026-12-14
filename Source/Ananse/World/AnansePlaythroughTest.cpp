// Legend of Ananse
//
// Development-only real-input playthrough:
//   Ananse.PlaythroughTest          the Prologue
//   Ananse.PlaythroughTest full     the whole slice: main menu (run the game with -menu), Settings,
//                                   the Prologue and its herald, then Act I (Odenkyem, the bind bridge,
//                                   the brood, Onini) to the "To be continued" card
// Menus are driven with pad buttons sent through Slate (as a real pad's are); the left stick is fed
// as Gamepad_LeftX / LeftY every frame.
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
#include "AnanseOwuoHerald.h"
#include "AnanseExplosivePot.h"
#include "AnanseHUDWidget.h"
#include "Engine/Engine.h"
#include "Framework/Application/SlateApplication.h"
#include "Containers/Ticker.h"
#include "AnanseLockOnTarget.h"
#include "AnansePauseMenuWidget.h"
#include "AnanseBindBridge.h"
#include "AnanseOnini.h"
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
	enum class EKind : uint8 { Walk, Fight, FightWaves, FightHerald, FightOnini, BindTo, Menu, Travel, PressUntil, WaitFor, Shot };

	struct FStep
	{
		EKind Kind = EKind::Walk;
		FString Name;
		FVector Target = FVector::ZeroVector;    // Walk: where to; Fight: centre
		float Radius = 150.f;                    // Walk: tolerance; Fight: radius
		float Timeout = 30.f;
		FKey Key;                                // PressUntil
		FString Map;                             // Travel: the map to arrive in
		FString Label;                           // BindTo: what to lock on to and Silk Bind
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
		FTSTicker::FDelegateHandle Ticker;
		float Accum = 0.f;
		bool bDone = false;
		bool bFull = false;
		int32 MenuStage = 0;
		float MenuTime = 0.f;
		FString MenuSeen;
		FVector2D SentStick = FVector2D::ZeroVector;
		float LastBind = -10.f;
		float LastPotBind = -10.f;
		/** Time a walk step has spent fighting something in the way (doesn't count against its timeout, up to 60 s) */
		float WalkFight = 0.f;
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

	/** A pad button as Slate sees it (menus): down and up */
	static void SlatePress(const FKey& Key)
	{
		const FKeyEvent Ev(Key, FModifierKeysState(), 0, false, 0, 0);
		FSlateApplication::Get().ProcessKeyDownEvent(Ev);
		FSlateApplication::Get().ProcessKeyUpEvent(Ev);
	}

	/** The world the game is playing now (changes when a level travels) */
	static UWorld* CurrentGameWorld()
	{
		for (const FWorldContext& Ctx : GEngine->GetWorldContexts())
		{
			if ((Ctx.WorldType == EWorldType::Game || Ctx.WorldType == EWorldType::PIE) && Ctx.World() && Ctx.World()->HasBegunPlay())
			{
				return Ctx.World();
			}
		}
		return nullptr;
	}

	static void BindWorld(UWorld* World)
	{
		G->World = World;
		G->Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		G->Actors.Reset();
		for (TActorIterator<AActor> It(World); It; ++It)
		{
#if WITH_EDITOR
			G->Actors.Add(It->GetActorLabel(), *It);
#endif
		}
		G->TelegraphStart.Reset();
		G->Slipped.Reset();
		G->ToRelease.Reset();
		G->SentStick = FVector2D::ZeroVector;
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
			// After Ananse, or simply standing in his way (a ghost come to investigate a sound)
			const bool bOnMe = (bHunting && FVector::Dist2D(It->GetActorLocation(), Here) <= 900.f) || FVector::Dist2D(It->GetActorLocation(), Here) <= 260.f;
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

		// Slip anything about to land. Telegraphs run in game time: G->Clock steps 1/30 s per test tick, at most one tick a frame,
		// so below 30 fps it runs slow and the bot would slip too late (it never slipped at all at 19 fps)
		const float Now = P->GetWorld()->GetTimeSeconds();
		for (AAnanseEnemyBase* E : Enemies)
		{
			const TWeakObjectPtr<AAnanseEnemyBase> Key(E);
			if (E->GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph)
			{
				if (!G->TelegraphStart.Contains(Key)) { G->TelegraphStart.Add(Key, Now); G->Slipped.Remove(Key); }
				const bool bClose = FVector::Dist2D(E->GetActorLocation(), Here) < E->AttackReach + 120.f;
				if (bClose && !G->Slipped.Contains(Key) && Now - G->TelegraphStart[Key] >= E->TelegraphTime - 0.14f - FApp::GetDeltaTime())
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
		// Twist anything broken in reach. Until one has gone into a hazard: if the broken one stands alone and a
		// live pot is near Ananse, first Silk Bind the pot (L2, locked on it) - it reels in beside the enemy -
		// then Twist sends the enemy into it (enemies keep away from pots on their own)
		if (AAnanseEnemyBase* Broken = UAnanseGA_Twist::FindTwistTarget(P))
		{
			if (UAnanseGA_Twist::GetOutcomeCount(EAnanseTwistOutcome::Hazard) == 0 && G->Clock - G->LastPotBind > 2.5f)
			{
				bool bAlone = true;
				for (TActorIterator<AAnanseEnemyBase> It(G->World.Get()); It; ++It)
				{
					if (*It != Broken && !It->IsDefeated() && FVector::Dist(It->GetActorLocation(), Broken->GetActorLocation()) < 900.f) { bAlone = false; break; }
				}
				AAnanseExplosivePot* Pot = nullptr;
				for (TActorIterator<AAnanseExplosivePot> It(G->World.Get()); It; ++It)
				{
					const float D = FVector::Dist(It->GetActorLocation(), Broken->GetActorLocation());
					if (!It->HasExploded() && D > 250.f && D < 1200.f) { Pot = *It; break; }
				}
				if (bAlone && Pot)
				{
					if (P->GetLockOnComponent()->GetLockedTarget() != Pot)
					{
						if (G->Clock - G->LastPress > 0.4f)
						{
							Face(Pot->GetActorLocation());
							Press(P->GetLockOnComponent()->IsLockedOn() ? EKeys::Gamepad_DPad_Right : EKeys::Gamepad_RightThumbstick);
							G->LastPress = G->Clock;
						}
						return;
					}
					Press(EKeys::Gamepad_LeftTrigger); // L2: the pot reels in beside the broken enemy
					G->LastPotBind = G->Clock;
					UE_LOG(LogAnanse, Display, TEXT("PLAYTEST INFO: binding %s beside broken %s for a hazard Twist"), *Pot->GetName(), *Broken->GetName());
					return;
				}
			}
			if (G->Clock - G->LastPotBind < 0.7f) { return; } // let the pot land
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
		G->WalkFight = 0.f;
		G->ClearFor = 0.f;
	}

	static void Tick()
	{
		// Level travel: wait for the next world, then carry on in it
		if (G->Steps.IsValidIndex(G->Index) && G->Steps[G->Index].Kind == EKind::Travel)
		{
			G->StepTime += 1.f / 30.f;
			UWorld* Now = CurrentGameWorld();
			if (Now && Now != G->World.Get() && Now->GetMapName().Contains(G->Steps[G->Index].Map) && UGameplayStatics::GetPlayerCharacter(Now, 0))
			{
				BindWorld(Now);
				NextStep(FString::Printf(TEXT("arrived in %s"), *Now->GetMapName()), true);
			}
			else if (G->StepTime > G->Steps[G->Index].Timeout)
			{
				NextStep(TEXT("TIMED OUT waiting for the level"), false);
			}
			return;
		}
		UWorld* World = G->World.Get();
		AAnanseCharacter* P = G->Player.Get();
		if (!World || !P || World->bIsTearingDown)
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
		const AAnanseGameMode* GameMode = World->GetAuthGameMode<AAnanseGameMode>();
		if (!GameMode) { return; }
		const bool bDead = GameMode->IsHandlingDeath();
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
			// Twist, made readable: the prompt showed, and each outcome happened at least once
			Report(UAnanseHUDWidget::GLastTwistPromptTime > 0.0, TEXT("the HUD showed a TWIST prompt over a broken enemy"));
			const int32 Fl = UAnanseGA_Twist::GetOutcomeCount(EAnanseTwistOutcome::Fling), Hz = UAnanseGA_Twist::GetOutcomeCount(EAnanseTwistOutcome::Hazard), Sh = UAnanseGA_Twist::GetOutcomeCount(EAnanseTwistOutcome::Shield);
			// Healthy enemies keep away from live pots, so the bot sets a hazard Twist up as a player would:
			// a pot bound beside a broken enemy (see FightTick)
			Report(Fl > 0 && Hz > 0 && Sh > 0, FString::Printf(TEXT("all three Twist outcomes in real play: %d FLUNG, %d into a hazard (a pot bound beside a broken enemy), %d SHIELD"), Fl, Hz, Sh));
			G->bDone = true;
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
			if (Threats.Num() > 0)
			{
				if (G->WalkFight < 60.f) { G->WalkFight += Dt; G->StepTime -= Dt; }
				FightTick(Threats);
				break;
			}
			if (P->GetLockOnComponent()->IsLockedOn() && G->Clock - G->LastPress > 1.0f) { Press(EKeys::Gamepad_RightThumbstick); G->LastPress = G->Clock; } // R3 again: release
			Face(S.Target + FVector(0.f, 0.f, 50.f));
			MoveToward(S.Target);
			if (FVector::Dist2D(P->GetActorLocation(), S.Target) < S.Radius) { NextStep(TEXT("reached"), true); }
			break;
		}
		case EKind::Fight:
		{
			TArray<AAnanseEnemyBase*> Enemies = EnemiesNear(S.Target, S.Radius);
			// A boss or elite of this fight that has wandered off (searching, gone home) still has to fall
			for (TActorIterator<AAnanseEnemyBase> It(World); It; ++It)
			{
				if (It->bIsBoss && !Cast<AAnanseOnini>(*It) && !Cast<AAnanseOwuoHerald>(*It) && !It->IsDefeated() && !Enemies.Contains(*It) && FVector::Dist2D(It->GetActorLocation(), S.Target) <= S.Radius * 2.f)
				{
					Enemies.Add(*It);
				}
			}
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
		case EKind::FightHerald:
		{
			// The Prologue boss can't be beaten: fight until he takes Ntikuma (a scripted loss)
			AAnanseOwuoHerald* Herald = nullptr;
			for (TActorIterator<AAnanseOwuoHerald> It(World); It; ++It) { Herald = *It; }
			if (!Herald || Herald->HasTakenNtikuma())
			{
				UE_LOG(LogAnanse, Display, TEXT("PLAYTEST INFO: herald fight lasted %.1f s, %d hits landed on him"), Herald ? Herald->GetFightTime() : 0.f, Herald ? Herald->GetHitsTaken() : 0);
				NextStep(TEXT("the herald took Ntikuma"), Herald != nullptr);
				break;
			}
			if (!Herald->IsDefeated() && P->InputEnabled())
			{
				FightTick({ Herald });
			}
			break;
		}
		case EKind::FightOnini:
		{
			AAnanseOnini* O = nullptr;
			for (TActorIterator<AAnanseOnini> It(World); It; ++It) { O = *It; }
			if (!O) { NextStep(TEXT("no Onini"), false); break; }
			if (O->GetPhase() == EAnanseOniniPhase::Defeated)
			{
				UE_LOG(LogAnanse, Display, TEXT("PLAYTEST INFO: Onini bound after %.1f s (avoided %d, thrashes %d)"), G->StepTime, O->GetAvoidedAttacks(), O->GetThrashCount());
				NextStep(TEXT("Onini is bound to the palm branch"), true);
				break;
			}
			if (O->IsDefeated()) { NextStep(TEXT("Onini died without the trick"), false); break; }
			const bool bReeling = O->GetPhase() == EAnanseOniniPhase::Trick;
			if (bReeling || (O->GetPhase() == EAnanseOniniPhase::Composure && G->Clock - G->LastBind > 3.f))
			{
				// Silk Bind (L2) while locked on him: in phase 3 it ties him to the palm branch
				if (P->GetLockOnComponent()->GetLockedTarget() != O)
				{
					if (G->Clock - G->LastPress > 0.5f)
					{
						Face(O->GetActorLocation());
						Press(P->GetLockOnComponent()->IsLockedOn() ? EKeys::Gamepad_DPad_Right : EKeys::Gamepad_RightThumbstick);
						G->LastPress = G->Clock;
					}
				}
				else if (G->Clock - G->LastBind > 1.5f && FVector::Dist2D(O->GetActorLocation(), P->GetActorLocation()) < 1400.f)
				{
					Press(EKeys::Gamepad_LeftTrigger);
					G->LastBind = G->Clock;
					break;
				}
				if (bReeling && O->GetAttackPhase() == EAnanseEnemyAttackPhase::Idle) { break; }
			}
			FightTick({ O });
			break;
		}
		case EKind::BindTo:
		{
			AActor* Target = Get<AActor>(*S.Label);
			if (S.Done && S.Done()) { NextStep(TEXT("done"), true); break; }
			if (!Target) { NextStep(TEXT("missing"), false); break; }
			if (P->GetLockOnComponent()->GetLockedTarget() != Target)
			{
				if (G->Clock - G->LastPress > 0.5f)
				{
					Face(IAnanseLockOnTarget::Execute_GetLockOnLocation(Target));
					Press(P->GetLockOnComponent()->IsLockedOn() ? EKeys::Gamepad_DPad_Right : EKeys::Gamepad_RightThumbstick);
					G->LastPress = G->Clock;
				}
			}
			else if (G->Clock - G->LastBind > 1.5f)
			{
				Press(EKeys::Gamepad_LeftTrigger); // L2
				G->LastBind = G->Clock;
			}
			break;
		}
		case EKind::Menu:
		{
			// The menus with pad buttons only
			AAnansePlayerController* APC = Cast<AAnansePlayerController>(PC());
			UAnansePauseMenuWidget* Menu = APC->GetMenu();
			G->MenuTime += Dt;
			if (G->MenuTime < 0.4f) { break; }
			G->MenuTime = 0.f;
			const TArray<FString> Rows = Menu ? Menu->GetRowLabels() : TArray<FString>();
			const int32 Focus = Menu ? Menu->GetFocusedRow() : INDEX_NONE;
			const FString Focused = Rows.IsValidIndex(Focus) ? Rows[Focus] : FString();
			auto Has = [&Rows](const TCHAR* T) { return Rows.ContainsByPredicate([T](const FString& R) { return R.Contains(T); }); };
			switch (G->MenuStage)
			{
			case 0: // the main menu is up at launch
				Report(Menu && Menu->GetPage() == EAnanseMenuPage::Main && Has(TEXT("New Journey")) && Has(TEXT("Options")) && Has(TEXT("Continue")) && Has(TEXT("Quit")) && UGameplayStatics::IsGamePaused(World),
					FString::Printf(TEXT("main menu at launch, game paused (%s)"), *FString::Join(Rows, TEXT(" | "))));
				Report(Focus != INDEX_NONE, FString::Printf(TEXT("a menu row has pad focus (%s)"), *Focused));
				G->MenuStage = 1;
				break;
			case 1: // D-pad down to Options, Cross (Continue, with no save, is skipped over)
				if (Focused.Contains(TEXT("Options"))) { SlatePress(EKeys::Gamepad_FaceButton_Bottom); G->MenuStage = 2; }
				else { SlatePress(EKeys::Gamepad_DPad_Down); }
				break;
			case 2: // Settings: D-pad right changes difficulty, left puts it back
				Report(Menu && Menu->GetPage() == EAnanseMenuPage::Settings && Has(TEXT("Difficulty")) && Has(TEXT("Graphics quality")) && Has(TEXT("Invert camera Y")) && Has(TEXT("Subtitles")),
					FString::Printf(TEXT("Cross on Options opens Settings (%d rows)"), Rows.Num()));
				G->MenuSeen = Focused;
				SlatePress(EKeys::Gamepad_DPad_Right);
				G->MenuStage = 3;
				break;
			case 3:
				Report(Focused.Contains(TEXT("Difficulty")) && Focused != G->MenuSeen, FString::Printf(TEXT("D-pad right changes a setting (%s -> %s)"), *G->MenuSeen, *Focused));
				SlatePress(EKeys::Gamepad_DPad_Left);
				G->MenuStage = 4;
				break;
			case 4:
				Report(Focused == G->MenuSeen, TEXT("D-pad left changes it back"));
				SlatePress(EKeys::Gamepad_FaceButton_Right); // Circle: back
				G->MenuStage = 5;
				break;
			case 5: // back on the main menu: find New Journey
				if (Menu && Menu->GetPage() == EAnanseMenuPage::Main)
				{
					if (Focused.Contains(TEXT("New Journey"))) { SlatePress(EKeys::Gamepad_FaceButton_Bottom); G->MenuStage = 6; }
					else { SlatePress(EKeys::Gamepad_DPad_Up); }
				}
				break;
			case 6:
				Report(!APC->IsPauseMenuOpen() && !UGameplayStatics::IsGamePaused(World), TEXT("New Journey (Cross) starts the tale"));
				Press(EKeys::Gamepad_Special_Right); // Options: pause
				G->MenuStage = 7;
				break;
			case 7:
				Report(APC->IsPauseMenuOpen() && Menu && Menu->GetPage() == EAnanseMenuPage::Pause && Has(TEXT("Restart from shrine")) && Has(TEXT("Settings")) && Has(TEXT("Quit to title")),
					FString::Printf(TEXT("Options opens the pause menu (%s)"), *FString::Join(Rows, TEXT(" | "))));
				SlatePress(EKeys::Gamepad_FaceButton_Right); // Circle: resume
				G->MenuStage = 8;
				break;
			default:
				NextStep(TEXT("menus done"), !APC->IsPauseMenuOpen());
				break;
			}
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
		default:
			break;
		}
	}

	static void Run(UWorld* World, bool bFull)
	{
		if (G.IsValid())
		{
			FWorldDelegates::OnWorldPreActorTick.Remove(G->PreTick);
			G->bDone = true;
		}
		G = MakeShared<FState>();
		G->bFull = bFull;
		G->World = World;
		G->PreTick = FWorldDelegates::OnWorldPreActorTick.AddLambda([](UWorld* W, ELevelTick, float)
		{
			// The left stick, every frame, relative to the camera (as a real stick)
			if (!G.IsValid() || G->bDone || W != G->World.Get() || !G->Player.IsValid() || !G->Player->GetController())
			{
				return;
			}
			APlayerController* P = Cast<APlayerController>(G->Player->GetController());
			FVector2D Stick = FVector2D::ZeroVector;
			if (G->bMove && !G->MoveDir.IsNearlyZero())
			{
				const FRotator Yaw(0.f, P->GetControlRotation().Yaw, 0.f);
				Stick = FVector2D(FVector::DotProduct(G->MoveDir, FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y)), FVector::DotProduct(G->MoveDir, FRotationMatrix(Yaw).GetUnitAxis(EAxis::X)));
			}
			if (!Stick.IsNearlyZero() || !G->SentStick.IsNearlyZero())
			{
				P->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX, (double)Stick.X, FApp::GetDeltaTime(), 1, true));
				P->InputKey(FInputKeyParams(EKeys::Gamepad_LeftY, (double)Stick.Y, FApp::GetDeltaTime(), 1, true));
				G->SentStick = Stick;
			}
		});
		BindWorld(World);
		auto Walk = [](const TCHAR* Name, FVector To, float Tol = 150.f, float Timeout = 30.f) { FStep S; S.Kind = EKind::Walk; S.Name = Name; S.Target = To; S.Radius = Tol; S.Timeout = Timeout; G->Steps.Add(S); };
		auto Fight = [](const TCHAR* Name, FVector Centre, float Radius, float Timeout) { FStep S; S.Kind = EKind::Fight; S.Name = Name; S.Target = Centre; S.Radius = Radius; S.Timeout = Timeout; G->Steps.Add(S); };
		auto Shot = [](const TCHAR* Name) { FStep S; S.Kind = EKind::Shot; S.Name = Name; G->Steps.Add(S); };
		auto PressUntil = [](const TCHAR* Name, FKey Key, FVector Look, TFunction<bool()> Done, float Timeout = 12.f) { FStep S; S.Kind = EKind::PressUntil; S.Name = Name; S.Key = Key; S.Target = Look; S.Done = MoveTemp(Done); S.Timeout = Timeout; G->Steps.Add(S); };
		auto WaitFor = [](const TCHAR* Name, TFunction<bool()> Done, float Timeout = 10.f) { FStep S; S.Kind = EKind::WaitFor; S.Name = Name; S.Done = MoveTemp(Done); S.Timeout = Timeout; G->Steps.Add(S); };
		auto FeetZ = []() { return G->Player->GetActorLocation().Z - 96.f; };

		if (bFull)
		{
			FStep M; M.Kind = EKind::Menu; M.Name = TEXT("menus with the pad: main menu, Settings, New Game, pause"); M.Timeout = 40.f; G->Steps.Add(M);
		}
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
		Walk(TEXT("past the herald shrine"), FVector(12850.f, 400.f, 0.f), 150.f, 120.f); // the herald may start the fight on the way
		WaitFor(TEXT("shrine lit before the herald"), []() { return G->World->GetAuthGameMode<AAnanseGameMode>()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Herald")); }, 3.f);
		Walk(TEXT("into the herald's arena"), FVector(13050.f, 400.f, 0.f));
		Shot(TEXT("07 Owuo's herald"));
		{ FStep S; S.Kind = EKind::FightHerald; S.Name = TEXT("herald: an unwinnable fight, then he takes Ntikuma"); S.Timeout = 110.f; G->Steps.Add(S); }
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

		if (bFull)
		{
			// ---- Act I: the Tano river
			{ FStep T; T.Kind = EKind::Travel; T.Name = TEXT("on to Act I"); T.Map = TEXT("Lvl_Act1_Tano"); T.Timeout = 40.f; G->Steps.Add(T); }
			WaitFor(TEXT("Act I card"), []() { return Cast<AAnansePlayerController>(PC())->GetCardTitle().ToString().Contains(TEXT("Act I")); }, 6.f);
			Shot(TEXT("10 Act I - The Tano river"));
			Walk(TEXT("floodplain: past the Silk Bind tutorial"), FVector(900.f, 0.f, 0.f));
			Fight(TEXT("floodplain: river spirits and young snakes"), FVector(2300.f, 0.f, 0.f), 1500.f, 150.f);
			Walk(TEXT("floodplain: down towards the river"), FVector(3250.f, -300.f, 0.f), 200.f);
			Shot(TEXT("11 Odenkyem the crocodile"));
			Fight(TEXT("Odenkyem, the mid-act elite"), FVector(3450.f, -700.f, 0.f), 1200.f, 180.f);
			Walk(TEXT("to the river bank"), FVector(3750.f, 0.f, 0.f), 120.f);
			{ FStep B; B.Kind = EKind::BindTo; B.Name = TEXT("bridge: lock on to the raised trunk (R3) and Silk Bind it (L2)"); B.Label = TEXT("River_Bridge"); B.Timeout = 20.f;
			  B.Done = []() { const AAnanseBindBridge* Br = Get<AAnanseBindBridge>(TEXT("River_Bridge")); return Br && Br->IsLowered(); }; G->Steps.Add(B); }
			Shot(TEXT("12 The bind bridge"));
			Walk(TEXT("across the bridge"), FVector(4450.f, 0.f, 0.f), 120.f);
			Walk(TEXT("onto the far bank"), FVector(5150.f, 0.f, 0.f), 150.f);
			Fight(TEXT("far bank: the brood"), FVector(5900.f, 0.f, 0.f), 1000.f, 150.f);
			Walk(TEXT("to the grove shrine"), FVector(6650.f, -500.f, 0.f), 200.f);
			WaitFor(TEXT("grove shrine lit (save, full Health)"), []() { return G->World->GetAuthGameMode<AAnanseGameMode>()->GetActiveCheckpoint() == Get<AActor>(TEXT("Shrine_Grove")); }, 3.f);
			Walk(TEXT("into Onini's lagoon"), FVector(7600.f, -100.f, 0.f), 600.f, 60.f);
			Shot(TEXT("13 Onini's lagoon"));
			{ FStep O; O.Kind = EKind::FightOnini; O.Name = TEXT("Onini: three phases, then Silk Bind him to the palm branch"); O.Timeout = 300.f; G->Steps.Add(O); }
			WaitFor(TEXT("victory card"), []() { return Cast<AAnansePlayerController>(PC())->GetCardTitle().ToString().Contains(TEXT("Onini is bound")); }, 4.f);
			Shot(TEXT("14 Onini is bound"));
			WaitFor(TEXT("the cost card (Ananse's good name)"), []() { return Cast<AAnansePlayerController>(PC())->GetCardTitle().ToString().Contains(TEXT("price of a trick")); }, 12.f);
			WaitFor(TEXT("end card: To be continued"), []() { return Cast<AAnansePlayerController>(PC())->GetCardTitle().ToString().Contains(TEXT("To be continued")); }, 12.f);
			Shot(TEXT("15 To be continued"));
		}

		G->Ticker = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Self = G](float Delta)
		{
			if (!G.IsValid() || G != Self || G->bDone)
			{
				return false;
			}
			G->Accum += Delta;
			if (G->Accum >= 1.f / 30.f)
			{
				G->Accum = FMath::Min(G->Accum - 1.f / 30.f, 0.1f);
				Tick();
			}
			return !G->bDone;
		}));
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAnansePlaythroughCommand(TEXT("Ananse.PlaythroughTest"),
	TEXT("Ananse.PlaythroughTest [full] [quit]: plays the Prologue (full: main menu to the end of Act I) with real pad input, no god mode and no teleports. Results: PLAYTEST lines; screenshots with the HUD."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bFull = Args.Contains(TEXT("full"));
		const bool bQuit = Args.Contains(TEXT("quit"));
		// Real time: the main menu pauses the game, so world timers wouldn't run
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World), bFull, Waited = 0.f](float Delta) mutable
		{
			Waited += Delta;
			if (Waited < 3.f) { return true; }
			if (UWorld* W = WeakWorld.Get()) { AnansePlaythrough::Run(W, bFull); }
			return false;
		}));
		if (bQuit)
		{
			FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float)
			{
				if (AnansePlaythrough::G.IsValid() && AnansePlaythrough::G->bDone)
				{
					FPlatformMisc::RequestExit(false);
					return false;
				}
				return true;
			}), 1.f);
		}
	}));

#endif // !UE_BUILD_SHIPPING
