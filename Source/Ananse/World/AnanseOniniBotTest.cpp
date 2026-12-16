// Legend of Ananse
//
// Development-only real-input bot for the Act I boss, Onini (Lvl_Act1_Tano):
//   Ananse.OniniBotTest [taunt] [quit]
// Plays the fight the way a person with a PS4 pad does. No god mode, no teleports, no paused AI and
// no console shortcuts once it starts: it comes back from the grove shrine the way a player does
// after a death there (the game's own checkpoint respawn), then walks into Onini's lagoon with the
// LEFT STICK (Gamepad_LeftX / LeftY fed through the player controller every frame, the same events a
// real stick sends) and fights with real button presses: R3 lock-on, Circle slip, Square strike,
// R2 throw / R1 recall, L2 Silk Bind, D-pad to switch target. It checks that Onini notices and
// chases, attacks, never stands idle while he should be fighting, takes hits, moves through all
// three phases and is finally tied to the palm branch (victory and end-of-slice cards).
//   (default) phase 3 is won with a Silk Bind on Onini, which draws him along the branch
//   taunt     phase 3 is won the folk-tale way: staff pinned in the branch, then the bind
//   wait      leaves him reeling first: he must thrash, then calm back into phase 2
// Works in the editor (-game) and in a packaged Development build (it finds actors by class).
// Results: ONINIBOT PASS/FAIL lines and a DONE summary.

#include "CoreMinimal.h"

#if !UE_BUILD_SHIPPING

#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseEnemyBase.h"
#include "AnanseGA_Twist.h"
#include "AnanseGameMode.h"
#include "AnanseHungryGhost.h"
#include "AnanseLockOnComponent.h"
#include "AnanseOnini.h"
#include "AnansePalmBranch.h"
#include "AnansePlayerController.h"
#include "AnanseShrine.h"
#include "AnanseStaffComponent.h"
#include "AnanseStaffProjectile.h"
#include "AnanseStoryTrigger.h"
#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerInput.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/App.h"
#include "TimerManager.h"

namespace AnanseOniniBot
{
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TWeakObjectPtr<AAnanseOnini> Onini;
		TWeakObjectPtr<AAnansePalmBranch> Branch;
		TWeakObjectPtr<AAnanseStoryTrigger> GroveTrigger;
		bool bTaunt = false;
		bool bWait = false;
		bool bQuit = false;
		int32 Passed = 0, Failed = 0;
		float Clock = 0.f;
		float LastPress = -10.f, LastAttack = -10.f, LastThrow = -10.f, LastBind = -10.f;
		int32 SwitchTries = 0;
		bool bVictoryChecked = false;
		bool bCostChecked = false;
		bool bThrown = false;
		TArray<FKey> ToRelease;
		TMap<TWeakObjectPtr<AAnanseEnemyBase>, float> OtherTelegraph;
		TSet<TWeakObjectPtr<AAnanseEnemyBase>> OtherSlipped;
		TWeakObjectPtr<AAnanseShrine> Shrine;
		int32 Twists = 0;
		float ClearFor = 0.f;

		// The stick: held every frame from the world's pre-tick, like a real pad sends it
		FVector2D Stick = FVector2D::ZeroVector;
		FVector2D SentStick = FVector2D::ZeroVector;
		FDelegateHandle PreTick;
		FTimerHandle Tick;

		// What the fight showed
		enum class EStage : uint8 { Brood, Enter, Fight, Won, Done } Stage = EStage::Brood;
		float StageTime = 0.f;
		bool bNoticed = false, bChased = false, bStickMoved = false;
		int32 Telegraphs = 0;
		bool bWasTelegraph = false;
		float TelegraphStart = 0.f;
		bool bSlipped = false;
		bool bWasAttacking = false;
		int32 OniniSlipped = 0;
		/** Fight frames, and how many had the camera inside Onini's body */
		int32 CamFrames = 0;
		int32 CamInside = 0;
		bool bCloseShot = false;
		/** Onini's signature (the Constriction): how many, its damage as a share of Ananse's max Health, how each ended */
		int32 Signatures = 0;
		float SigShare = 0.f;
		int32 SigSlipped = 0;
		int32 SigLanded = 0;
		float SigHealthLost = 0.f;
		bool bSigActive = false;
		float HealthAtSig = 0.f;
		float SigStart = 0.f;
		bool bSigShot = false;
		int32 Slips = 0, Hits = 0, Deaths = 0;
		bool bWasDead = false;
		float LastHealth = -1.f, LastComposure = -1.f;
		float HealthLostP1 = 0.f, ComposureLostP2 = 0.f, HealthLostP2 = 0.f;
		float IdleFor = 0.f, MaxIdle = 0.f;
		FVector LastOniniLoc = FVector::ZeroVector;
		EAnanseOniniPhase LastPhase = EAnanseOniniPhase::Patterns;
		float PhaseStart = 0.f;
		bool bSawStretched = false;
		bool bDiedByDamage = false;
		bool bShotP2 = false, bShotP3 = false;
	};
	static TSharedPtr<FState> G;

	static void Check(bool bOk, const FString& What)
	{
		bOk ? ++G->Passed : ++G->Failed;
		UE_LOG(LogAnanse, Display, TEXT("ONINIBOT %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}
	static AAnansePlayerController* PC() { return G->Player.IsValid() ? Cast<AAnansePlayerController>(G->Player->GetController()) : nullptr; }
	static float Attr(const IAbilitySystemInterface* E, const FGameplayAttribute& A) { return E && E->GetAbilitySystemComponent() ? E->GetAbilitySystemComponent()->GetNumericAttribute(A) : 0.f; }
	/** The base class, whose InputKey is the one the engine calls for pad events */
	static APlayerController* Pad() { return PC(); }
	static void Shot(const TCHAR* What) { UE_LOG(LogAnanse, Display, TEXT("ONINIBOT SHOT: %s"), What); PC()->ConsoleCommand(TEXT("shot showui"), true); }

	/** Press a button through the real input path; released on the next bot tick */
	static void Press(const FKey& Key)
	{
		Pad()->InputKey(FInputKeyParams(Key, IE_Pressed, 1.0, true));
		if (Key.IsAxis1D())
		{
			Pad()->InputKey(FInputKeyParams(Key, 1.0, 0.016f, 1, true)); // L2 / R2 are analogue triggers
		}
		G->ToRelease.Add(Key);
	}

	/** Point the camera (what the right stick does) */
	static void Face(const FVector& Where)
	{
		const FRotator Look = (Where - G->Player->GetActorLocation()).Rotation();
		PC()->SetControlRotation(FRotator(FMath::Clamp(Look.Pitch, -40.f, 40.f) - 8.f, Look.Yaw, 0.f));
	}

	/** Lean the left stick towards a world point, relative to where the camera looks */
	static void StickToward(const FVector& Where, float Amount = 1.f)
	{
		FVector Dir = Where - G->Player->GetActorLocation();
		Dir.Z = 0.f;
		if (Dir.SizeSquared() < 1.f) { G->Stick = FVector2D::ZeroVector; return; }
		Dir.Normalize();
		const FRotator Yaw(0.f, PC()->GetControlRotation().Yaw, 0.f);
		const FVector Fwd = FRotationMatrix(Yaw).GetUnitAxis(EAxis::X);
		const FVector Right = FRotationMatrix(Yaw).GetUnitAxis(EAxis::Y);
		G->Stick = FVector2D(FVector::DotProduct(Dir, Right), FVector::DotProduct(Dir, Fwd)) * Amount;
	}

	static void FeedStick()
	{
		APlayerController* P = PC();
		if (!P) { return; }
		// A real stick sends both axes every frame it is off centre, and one zero when it returns
		if (!G->Stick.IsNearlyZero() || !G->SentStick.IsNearlyZero())
		{
			const float Dt = FApp::GetDeltaTime();
			P->InputKey(FInputKeyParams(EKeys::Gamepad_LeftX, (double)G->Stick.X, Dt, 1, true));
			P->InputKey(FInputKeyParams(EKeys::Gamepad_LeftY, (double)G->Stick.Y, Dt, 1, true));
			G->SentStick = G->Stick;
		}
		// Any stretch of the run where the stick alone has Ananse walking counts (he may already be at the lagoon's
		// edge when the walk-in stage starts)
		if (!G->Stick.IsNearlyZero() && G->Player.IsValid() && G->Player->GetVelocity().Size2D() > 150.f)
		{
			G->bStickMoved = true;
		}
	}

	static AActor* Locked() { return G->Player->GetLockOnComponent()->GetLockedTarget(); }

	/** Lock on to a target with R3 (and the D-pad to switch) as a player would */
	static bool LockOnto(AActor* Want)
	{
		if (Locked() == Want) { G->SwitchTries = 0; return true; }
		if (G->Clock - G->LastPress < 0.4f) { return false; }
		if (!Locked())
		{
			Face(IAnanseLockOnTarget::Execute_GetLockOnLocation(Want)); // camera on it (right stick), then R3
			Press(EKeys::Gamepad_RightThumbstick);
		}
		else if (G->SwitchTries < 3)
		{
			Press(EKeys::Gamepad_DPad_Right); // switch target
			G->SwitchTries++;
		}
		else
		{
			Press(EKeys::Gamepad_RightThumbstick); // R3 again: let go, then lock again facing the right one
			G->SwitchTries = 0;
		}
		G->LastPress = G->Clock;
		return false;
	}

	/** Anything else after Ananse (the far bank's brood, near the shrine) */
	static AAnanseEnemyBase* OtherThreat()
	{
		const FVector Here = G->Player->GetActorLocation();
		for (TActorIterator<AAnanseEnemyBase> It(G->World.Get()); It; ++It)
		{
			if (*It == G->Onini.Get() || It->IsDefeated() || Cast<AAnanseTrainingDummy>(*It)) { continue; }
			const AAnanseHungryGhost* Ghost = Cast<AAnanseHungryGhost>(*It);
			if (((Ghost && Ghost->bAware) || It->IsAttacking()) && FVector::Dist2D(It->GetActorLocation(), Here) < 450.f)
			{
				return *It;
			}
		}
		return nullptr;
	}

	static bool GTakeSig = false;

	/** Slip Onini's blow just before it lands (Circle); true if it pressed */
	static bool SlipIfNeeded(AAnanseEnemyBase* E)
	{
		if (GTakeSig && E->bSignatureAttack) { return false; }
		if (E->GetAttackPhase() != EAnanseEnemyAttackPhase::Telegraph || G->bSlipped) { return false; }
		const float Dist = FVector::Dist2D(E->GetActorLocation(), G->Player->GetActorLocation());
		if (Dist < E->AttackReach + 150.f && G->Clock - G->TelegraphStart >= E->TelegraphTime - 0.16f)
		{
			G->Stick = FVector2D::ZeroVector;
			Press(EKeys::Gamepad_FaceButton_Right); // Circle
			G->bSlipped = true;
			G->Slips++;
			return true;
		}
		return false;
	}

	/** A careful fight with anything else (the brood): slip, Twist the broken, staff from range, strike up close */
	static void FightOther(AAnanseEnemyBase* E)
	{
		AAnanseCharacter* P = G->Player.Get();
		const float Dist = FVector::Dist2D(E->GetActorLocation(), P->GetActorLocation());
		if (E->GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph)
		{
			const TWeakObjectPtr<AAnanseEnemyBase> Key(E);
			if (!G->OtherTelegraph.Contains(Key)) { G->OtherTelegraph.Add(Key, G->Clock); }
			if (Dist < E->AttackReach + 120.f && !G->OtherSlipped.Contains(Key) && G->Clock - G->OtherTelegraph[Key] >= E->TelegraphTime - 0.14f)
			{
				Press(EKeys::Gamepad_FaceButton_Right); // Circle
				G->OtherSlipped.Add(Key);
				return;
			}
		}
		else
		{
			G->OtherTelegraph.Remove(TWeakObjectPtr<AAnanseEnemyBase>(E));
			G->OtherSlipped.Remove(TWeakObjectPtr<AAnanseEnemyBase>(E));
		}
		if (UAnanseGA_Twist::FindTwistTarget(P))
		{
			if (G->Clock - G->LastPress > 0.3f) { Press(EKeys::Gamepad_FaceButton_Top); G->LastPress = G->Clock; G->Twists++; } // Triangle
			return;
		}
		if (!LockOnto(E)) { return; }
		UAnanseStaffComponent* Staff = P->GetStaffComponent();
		if (G->bThrown && G->Clock - G->LastThrow > 1.0f) { Press(EKeys::Gamepad_RightShoulder); G->bThrown = false; return; }
		if (Staff->HasStaffInHand() && Dist > 450.f && Dist < 1500.f && G->Clock - G->LastThrow > 3.0f)
		{
			Press(EKeys::Gamepad_RightTrigger); G->LastThrow = G->Clock; G->bThrown = true; return;
		}
		if (Dist > 160.f) { StickToward(E->GetActorLocation()); }
		else if (G->Clock - G->LastAttack > 0.32f && Staff->HasStaffInHand()) { Press(EKeys::Gamepad_FaceButton_Left); G->LastAttack = G->Clock; }
	}

	/** One bot frame against Onini */
	static void FightOnini(AAnanseOnini* O)
	{
		AAnanseCharacter* P = G->Player.Get();
		UAnanseStaffComponent* Staff = P->GetStaffComponent();
		const float Dist = FVector::Dist2D(O->GetActorLocation(), P->GetActorLocation());
		const EAnanseOniniPhase Phase = O->GetPhase();

		if (Phase == EAnanseOniniPhase::Trick && G->bTaunt && !O->IsStretched())
		{
			// The folk trick: pin the staff in the palm branch to make him prove his length
			AAnansePalmBranch* B = G->Branch.Get();
			if (!Staff->HasStaffInHand())
			{
				if (G->Clock - G->LastThrow > 1.0f && !(Staff->GetActiveStaff() && Staff->GetActiveStaff()->GetPinnedActor() == B)) { Press(EKeys::Gamepad_RightShoulder); G->LastThrow = G->Clock; }
				return;
			}
			const FVector Spot = B->GetEnd() + FVector(450.f, -250.f, 0.f);
			if (FVector::Dist2D(P->GetActorLocation(), Spot) > 900.f) { StickToward(Spot); return; }
			if (!LockOnto(B)) { return; }
			if (G->Clock - G->LastThrow > 2.0f) { Press(EKeys::Gamepad_RightTrigger); G->LastThrow = G->Clock; } // R2
			return;
		}

		if (SlipIfNeeded(O))
		{
			return;
		}
		if (!LockOnto(O))
		{
			// Too far to lock on (e.g. back from the shrine after a death): walk back to him rather than stand there
			if (Dist > 1200.f) { Face(O->GetActorLocation()); StickToward(O->GetActorLocation()); }
			return;
		}
		switch (Phase)
		{
		case EAnanseOniniPhase::Patterns:
			// Learn his patterns: stay at lunge distance and let him come, slip each blow
			if (O->GetGhostState() == EAnanseGhostState::Recover && Dist < 260.f && Staff->HasStaffInHand() && G->Clock - G->LastAttack > 0.32f)
			{
				Press(EKeys::Gamepad_FaceButton_Left); // a strike while he recovers: it barely marks him
				G->LastAttack = G->Clock;
			}
			else if (Dist > 520.f) { StickToward(O->GetActorLocation(), 0.8f); }
			else if (Dist < 300.f) { StickToward(P->GetActorLocation() * 2.f - O->GetActorLocation(), 0.6f); }
			else { G->Stick = FVector2D::ZeroVector; }
			break;
		case EAnanseOniniPhase::Composure:
			// Tricks shake him: staff pins (R2 / R1), Silk Bind (L2), strikes (Square)
			if (G->bThrown && G->Clock - G->LastThrow > 0.7f) { Press(EKeys::Gamepad_RightShoulder); G->bThrown = false; break; }
			if (Staff->HasStaffInHand() && Dist > 300.f && Dist < 1500.f && G->Clock - G->LastThrow > 1.4f)
			{
				Press(EKeys::Gamepad_RightTrigger); G->LastThrow = G->Clock; G->bThrown = true; break;
			}
			if (G->Clock - G->LastBind > 3.0f && Dist < 1400.f) { Press(EKeys::Gamepad_LeftTrigger); G->LastBind = G->Clock; break; }
			if (Dist > 190.f) { StickToward(O->GetActorLocation()); }
			else if (G->Clock - G->LastAttack > 0.32f && Staff->HasStaffInHand()) { G->Stick = FVector2D::ZeroVector; Press(EKeys::Gamepad_FaceButton_Left); G->LastAttack = G->Clock; }
			break;
		case EAnanseOniniPhase::Trick:
			if (G->bWait && O->GetCalmCount() == 0)
			{
				// Leave him reeling: he should thrash (slipped above) and in time calm back into phase 2
				G->Stick = FVector2D::ZeroVector;
				break;
			}
			// He is reeling: Silk Bind him to the fallen palm branch
			if (!Staff->HasStaffInHand() && G->Clock - G->LastThrow > 0.7f && !(Staff->GetActiveStaff() && Staff->GetActiveStaff()->GetPinnedActor() == G->Branch.Get()))
			{
				Press(EKeys::Gamepad_RightShoulder); G->LastThrow = G->Clock; break;
			}
			// Close enough that the bind reaches him wherever he thrashes
			if (Dist > 900.f) { StickToward(O->GetActorLocation()); break; }
			G->Stick = FVector2D::ZeroVector;
			if (G->Clock - G->LastBind > 1.5f) { Press(EKeys::Gamepad_LeftTrigger); G->LastBind = G->Clock; }
			break;
		default:
			break;
		}
	}

	static void Finish()
	{
		UWorld* World = G->World.Get();
		G->Stick = FVector2D::ZeroVector;
		FeedStick();
		if (World) { World->GetTimerManager().ClearTimer(G->Tick); }
		FWorldDelegates::OnWorldPreActorTick.Remove(G->PreTick);
		G->Stage = FState::EStage::Done;
		UE_LOG(LogAnanse, Display, TEXT("ONINIBOT DONE: %d passed, %d failed; %d Onini attacks, %d slips, %d hits on Onini, %d deaths, longest idle %.1f s (%s)"),
			G->Passed, G->Failed, G->Telegraphs, G->Slips, G->Hits, G->Deaths, G->MaxIdle, G->bTaunt ? TEXT("taunt") : TEXT("bind"));
		if (G->bQuit)
		{
			FTimerHandle H;
			if (World) { World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([]() { FPlatformMisc::RequestExit(false); }), 1.0f, false); }
			else { FPlatformMisc::RequestExit(false); }
		}
	}

	static void Tick()
	{
		UWorld* World = G->World.Get();
		AAnanseCharacter* P = G->Player.Get();
		AAnanseOnini* O = G->Onini.Get();
		if (!World || !P || !O || !PC())
		{
			return;
		}
		constexpr float Dt = 1.f / 30.f;
		G->Clock += Dt;
		G->StageTime += Dt;
		for (const FKey& K : G->ToRelease)
		{
			if (K.IsAxis1D()) { Pad()->InputKey(FInputKeyParams(K, 0.0, 0.016f, 1, true)); }
			Pad()->InputKey(FInputKeyParams(K, IE_Released, 0.0, true));
		}
		G->ToRelease.Reset();

		// ---- Watch Onini
		if (O->GetGhostState() == EAnanseGhostState::Noticed) { G->bNoticed = true; }
		if (O->GetGhostState() == EAnanseGhostState::Chase) { G->bChased = true; }
		const bool bTele = O->GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph;
		if (bTele && !G->bWasTelegraph) { G->Telegraphs++; G->TelegraphStart = G->Clock; G->bSlipped = false; }
		if (bTele && !G->bWasTelegraph && O->bSignatureAttack)
		{
			G->Signatures++;
			G->bSigActive = true;
			const float AnanseMax = Attr(G->Player.Get(), UAnanseAttributeSet::GetMaxHealthAttribute());
			G->SigShare = AnanseMax > 0.f ? O->AttackDamage / AnanseMax : 0.f;
			G->HealthAtSig = Attr(G->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
			G->SigStart = G->Clock;
		}
		G->bWasTelegraph = bTele;
		if (!O->IsDefeated() && !O->IsHidden())
		{
			G->CamFrames++;
			if (P->IsAnanseHiddenByBoss()) { G->CamInside++; }
			if (!G->bCloseShot && FVector::Dist2D(O->GetActorLocation(), P->GetActorLocation()) < 450.f && P->GetBossCameraBlend() > 0.99f && G->StageTime > 4.f)
			{
				G->bCloseShot = true;
				Shot(TEXT("camera with Onini close"));
			}
		}
		if (G->bSigActive && bTele && !G->bSigShot && G->Clock - G->SigStart > 0.5f)
		{
			// Turn the camera onto Onini, then take the shot a moment later
			FRotator R = (O->GetActorLocation() + FVector(0.f, 0.f, 120.f) - G->Player->GetActorLocation()).Rotation();
			R.Pitch -= 8.f;
			PC()->SetControlRotation(R);
			if (G->Clock - G->SigStart > 0.9f) { G->bSigShot = true; Shot(TEXT("the Constriction winding up")); }
		}
		// The game's own verdict on each of Onini's blows: slipped or not
		const bool bAttacking = O->IsAttacking();
		if (G->bWasAttacking && !bAttacking)
		{
			const EAnanseAttackOutcome Res = O->GetLastAttackOutcome();
			if (Res == EAnanseAttackOutcome::Slipped || Res == EAnanseAttackOutcome::PerfectSlip) { G->OniniSlipped++; }
			if (G->bSigActive)
			{
				G->bSigActive = false;
				const float AnanseMax = Attr(G->Player.Get(), UAnanseAttributeSet::GetMaxHealthAttribute());
				const float Lost = G->HealthAtSig - Attr(G->Player.Get(), UAnanseAttributeSet::GetHealthAttribute());
				if (Res == EAnanseAttackOutcome::Slipped || Res == EAnanseAttackOutcome::PerfectSlip) { G->SigSlipped++; }
				else if (Res == EAnanseAttackOutcome::Hit) { G->SigLanded++; G->SigHealthLost = FMath::Max(G->SigHealthLost, AnanseMax > 0.f ? Lost / AnanseMax : 0.f); }
				UE_LOG(LogAnanse, Display, TEXT("ONINIBOT INFO: Constriction %s (Ananse lost %.0f Health)"), *UEnum::GetValueAsString(Res), Lost);
			}
		}
		G->bWasAttacking = bAttacking;
		const float Health = Attr(O, UAnanseAttributeSet::GetHealthAttribute());
		const float Composure = Attr(O, UAnanseAttributeSet::GetComposureAttribute());
		if (G->LastHealth >= 0.f)
		{
			const float HLost = G->LastHealth - Health, CLost = G->LastComposure - Composure;
			if (HLost > 0.f || CLost > 0.f) { G->Hits++; }
			if (O->GetPhase() == EAnanseOniniPhase::Patterns && HLost > 0.f) { G->HealthLostP1 += HLost; }
			if (O->GetPhase() == EAnanseOniniPhase::Composure) { G->ComposureLostP2 += FMath::Max(0.f, CLost); G->HealthLostP2 += FMath::Max(0.f, HLost); }
		}
		G->LastHealth = Health;
		G->LastComposure = Composure;
		if (O->IsStretched()) { G->bSawStretched = true; }
		if (O->IsDefeated() && O->GetPhase() != EAnanseOniniPhase::Defeated) { G->bDiedByDamage = true; }

		// Responsiveness: while he should be fighting (aware, not stunned, Ananse close) he must move or attack
		const bool bShouldFight = G->Stage == FState::EStage::Fight && O->bAware && O->GetPhase() < EAnanseOniniPhase::Trick
			&& O->GetGhostState() != EAnanseGhostState::Stunned && FVector::Dist2D(O->GetActorLocation(), P->GetActorLocation()) < 1500.f;
		const bool bActive = O->IsAttacking() || FVector::Dist2D(O->GetActorLocation(), G->LastOniniLoc) > 2.f;
		G->IdleFor = (bShouldFight && !bActive) ? G->IdleFor + Dt : 0.f;
		G->MaxIdle = FMath::Max(G->MaxIdle, G->IdleFor);
		G->LastOniniLoc = O->GetActorLocation();

		if (O->GetPhase() != G->LastPhase)
		{
			UE_LOG(LogAnanse, Display, TEXT("ONINIBOT INFO: %s -> %s after %.1f s (attacks %d, slips %d, hits %d)"), *UEnum::GetValueAsString(G->LastPhase), *UEnum::GetValueAsString(O->GetPhase()),
				G->Clock - G->PhaseStart, G->Telegraphs, G->Slips, G->Hits);
			G->LastPhase = O->GetPhase();
			G->PhaseStart = G->Clock;
		}
		if (FMath::Fmod(G->Clock, 5.f) < Dt)
		{
			UE_LOG(LogAnanse, Display, TEXT("ONINIBOT STATUS: t %.0f, phase %s, ghost %s, Onini H %.0f C %.0f, dist %.0f, Ananse H %.0f, locked %s, stick %s, slips %d"),
				G->Clock, *UEnum::GetValueAsString(O->GetPhase()), *UEnum::GetValueAsString(O->GetGhostState()), Health, Composure,
				FVector::Dist2D(O->GetActorLocation(), P->GetActorLocation()), P->GetAbilitySystemComponent()->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute()),
				*GetNameSafe(Locked()), *G->Stick.ToString(), G->Slips);
		}

		// ---- Deaths: carry on from the checkpoint like a player
		const bool bDead = World->GetAuthGameMode<AAnanseGameMode>()->IsHandlingDeath();
		if (bDead && !G->bWasDead) { G->Deaths++; UE_LOG(LogAnanse, Display, TEXT("ONINIBOT INFO: Ananse died (%d), back from the shrine"), G->Deaths); }
		G->bWasDead = bDead;
		if (bDead) { G->Stick = FVector2D::ZeroVector; return; }

		// takesig: stand in the Constriction on purpose (walk into Onini, no slip) to prove its toll
		if (GTakeSig && (G->bStickMoved || G->Stage != FState::EStage::Enter) && O->bSignatureAttack && O->IsAttacking())
		{
			StickToward(O->GetActorLocation(), FVector::Dist2D(O->GetActorLocation(), P->GetActorLocation()) > 220.f ? 1.f : 0.f);
			return;
		}

		G->Stick = FVector2D::ZeroVector;
		switch (G->Stage)
		{
		case FState::EStage::Brood:
		{
			// The far bank's brood comes first, as the objective says ("clear the brood, then rest at the shrine")
			AAnanseEnemyBase* Nearest = nullptr;
			float Best = TNumericLimits<float>::Max();
			for (TActorIterator<AAnanseEnemyBase> It(World); It; ++It)
			{
				if (*It == O || It->IsDefeated() || Cast<AAnanseTrainingDummy>(*It) || It->IsHeldAsShield()) { continue; }
				const float D = FVector::Dist2D(It->GetActorLocation(), G->Shrine->GetActorLocation());
				const float DMe = FVector::Dist2D(It->GetActorLocation(), P->GetActorLocation());
				if (D < 2000.f && It->GetActorLocation().X < 7100.f && DMe < Best) { Best = DMe; Nearest = *It; }
			}
			if (SlipIfNeeded(O)) { break; } // Onini may already be on Ananse while the brood is fought
			if (Nearest) { G->ClearFor = 0.f; FightOther(Nearest); }
			else if ((G->ClearFor += Dt) > 1.5f || G->StageTime > 150.f)
			{
				Check(!Nearest, FString::Printf(TEXT("cleared the far bank's brood with the pad first (%.1f s, %d Twists)"), G->StageTime, G->Twists));
				G->Stage = FState::EStage::Enter;
				G->StageTime = 0.f;
			}
			break;
		}
		case FState::EStage::Enter:
		{
			// Walk into the lagoon with the left stick
			const FVector Into(7700.f, -100.f, P->GetActorLocation().Z);
			if (AAnanseEnemyBase* E = OtherThreat()) { FightOther(E); break; }
			if (Locked() && G->Clock - G->LastPress > 1.f) { Press(EKeys::Gamepad_RightThumbstick); G->LastPress = G->Clock; }
			Face(Into + FVector(0.f, 0.f, 50.f));
			StickToward(Into);
			if (P->GetVelocity().Size2D() > 150.f) { G->bStickMoved = true; }
			const bool bIn = P->GetActorLocation().X > 7400.f;
			if (SlipIfNeeded(O)) { break; }
			if ((bIn && O->bAware) || G->StageTime > 40.f)
			{
				Check(G->bStickMoved, TEXT("the left stick walks Ananse (Gamepad_LeftX / LeftY through the controller)"));
				Check(bIn, FString::Printf(TEXT("walked into the lagoon (at %s, %.1f s)"), *P->GetActorLocation().ToCompactString(), G->StageTime));
				Check(!G->GroveTrigger.IsValid() || G->GroveTrigger->HasFired(), TEXT("the lagoon trigger fired on walking in (grove card)"));
				Check(O->bAware && G->bNoticed, TEXT("Onini notices Ananse"));
				Check(O->GetController() != nullptr, FString::Printf(TEXT("Onini is driven by an AI controller (%s)"), *GetNameSafe(O->GetController())));
				Shot(TEXT("onini-bot 1 walked into the lagoon"));
				G->Stage = FState::EStage::Fight;
				G->StageTime = 0.f;
			}
			break;
		}
		case FState::EStage::Fight:
		{
			if (O->GetPhase() == EAnanseOniniPhase::Composure && !G->bShotP2) { G->bShotP2 = true; Shot(TEXT("onini-bot 2 phase 2")); }
			if (O->GetPhase() == EAnanseOniniPhase::Trick && !G->bShotP3) { G->bShotP3 = true; Shot(TEXT("onini-bot 3 reeling")); }
			if (O->GetPhase() == EAnanseOniniPhase::Defeated || O->IsDefeated() || G->StageTime > 300.f)
			{
				Check(G->bChased, TEXT("Onini chases Ananse"));
				Check(G->Telegraphs >= 3, FString::Printf(TEXT("Onini attacks (%d lunges and coils wound up)"), G->Telegraphs));
				Check(G->MaxIdle < 5.f, FString::Printf(TEXT("Onini never stands idle while he should fight (longest %.1f s)"), G->MaxIdle));
				Check(G->Hits > 0, FString::Printf(TEXT("Onini takes hits (%d; phase 1 Health lost %.0f, phase 2 Health lost %.0f)"), G->Hits, G->HealthLostP1, G->HealthLostP2));
				Check(G->CamFrames > 0 && G->CamInside <= G->CamFrames / 50, FString::Printf(TEXT("the camera keeps out of Onini's body and he never hides Ananse (%d of %d frames)"), G->CamInside, G->CamFrames));
				Check(G->Signatures >= 1, FString::Printf(TEXT("Onini uses his signature, the Constriction (%d times; %d slipped, %d landed)"), G->Signatures, G->SigSlipped, G->SigLanded));
				Check(G->SigShare >= 0.4f && G->SigShare <= 0.5f, FString::Printf(TEXT("the Constriction is worth %.0f%% of Ananse's Health (40-50%%)"), G->SigShare * 100.f));
				if (GTakeSig) { Check(G->SigLanded > 0, FString::Printf(TEXT("takesig: Ananse stood in a Constriction (%d landed)"), G->SigLanded)); }
				if (G->SigLanded > 0) { Check(G->SigHealthLost >= 0.3f, FString::Printf(TEXT("a landed Constriction takes a heavy toll (%.0f%% of his Health)"), G->SigHealthLost * 100.f)); }
				Check(G->OniniSlipped > 0, FString::Printf(TEXT("Circle slips Onini's blows (the game counted %d slipped of %d; the bot pressed Circle %d times for him)"), G->OniniSlipped, G->Telegraphs, G->Slips));
				Check(G->ComposureLostP2 > 0.f, FString::Printf(TEXT("phase 2: staff, silk and strikes drain his Composure (%.0f)"), G->ComposureLostP2));
				Check(!G->bDiedByDamage, TEXT("Onini can't be beaten by plain damage (only the palm-branch trick)"));
				if (G->bWait)
				{
					Check(O->GetThrashCount() >= 2, FString::Printf(TEXT("left reeling, Onini thrashes (%d thrashes)"), O->GetThrashCount()));
					Check(O->GetCalmCount() >= 1, FString::Printf(TEXT("left too long, he calms back into phase 2 (%d), then breaks again"), O->GetCalmCount()));
				}
				if (G->bTaunt) { Check(G->bSawStretched, TEXT("staff pinned in the branch: Onini stretches along it")); }
				Check(O->GetPhase() == EAnanseOniniPhase::Defeated && O->IsDefeated(), FString::Printf(TEXT("Onini is bound to the palm branch (phase %s, %.1f s of fight)"), *UEnum::GetValueAsString(O->GetPhase()), G->StageTime));
				G->Stage = FState::EStage::Won;
				G->StageTime = 0.f;
				break;
			}
			if (SlipIfNeeded(O)) { break; }
			if (O->GetPhase() < EAnanseOniniPhase::Trick)
			{
				if (AAnanseEnemyBase* E = OtherThreat()) { FightOther(E); break; }
			}
			FightOnini(O);
			break;
		}
		case FState::EStage::Won:
			if (G->StageTime > 0.6f && !G->bVictoryChecked)
			{
				G->bVictoryChecked = true;
				Check(PC()->GetCardTitle().ToString().Contains(TEXT("Onini is bound")), FString::Printf(TEXT("victory card (\"%s\")"), *PC()->GetCardTitle().ToString()));
				Shot(TEXT("onini-bot 4 Onini is bound"));
			}
			if (G->StageTime > 9.f && !G->bCostChecked)
			{
				G->bCostChecked = true;
				Check(PC()->GetCardTitle().ToString().Contains(TEXT("price of a trick")), FString::Printf(TEXT("the cost card: Ananse's good name (\"%s\")"), *PC()->GetCardTitle().ToString()));
			}
			if (G->StageTime > 17.f)
			{
				Check(PC()->GetCardTitle().ToString().Contains(TEXT("To be continued")), FString::Printf(TEXT("end card (\"%s\")"), *PC()->GetCardTitle().ToString()));
				Finish();
			}
			break;
		default:
			break;
		}
	}

	static void Run(UWorld* World, bool bTaunt, bool bQuit, bool bWait)
	{
		if (G.IsValid()) { FWorldDelegates::OnWorldPreActorTick.Remove(G->PreTick); }
		G = MakeShared<FState>();
		G->World = World;
		G->bTaunt = bTaunt;
		G->bWait = bWait;
		G->bQuit = bQuit;
		G->Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0));
		for (TActorIterator<AAnanseOnini> It(World); It; ++It) { G->Onini = *It; }
		for (TActorIterator<AAnansePalmBranch> It(World); It; ++It) { G->Branch = *It; }
		AAnanseShrine* Shrine = nullptr;
		if (G->Onini.IsValid())
		{
			float Best = TNumericLimits<float>::Max();
			for (TActorIterator<AAnanseShrine> It(World); It; ++It)
			{
				const float D = FVector::Dist(It->GetActorLocation(), G->Onini->GetActorLocation());
				if (D < Best) { Best = D; Shrine = *It; }
			}
			for (TActorIterator<AAnanseStoryTrigger> It(World); It; ++It)
			{
				if (It->Title.ToString().Contains(TEXT("palm grove"))) { G->GroveTrigger = *It; }
			}
		}
		if (!G->Player.IsValid() || !G->Onini.IsValid() || !G->Branch.IsValid() || !Shrine || !PC())
		{
			Check(false, TEXT("Ananse, Onini, the palm branch and the grove shrine are in the level (run it in Lvl_Act1_Tano)"));
			Finish();
			return;
		}
		Check(true, TEXT("Ananse, Onini, the palm branch and the grove shrine are in the level"));
		Check(!G->Player->IsGodMode(), TEXT("god mode is off"));

		// Back from the grove shrine, as after a death there: the game's own checkpoint respawn
		G->Shrine = Shrine;
		Shrine->Activate(G->Player.Get());
		World->GetAuthGameMode<AAnanseGameMode>()->RespawnAtCheckpoint(PC());
		G->LastOniniLoc = G->Onini->GetActorLocation();

		G->PreTick = FWorldDelegates::OnWorldPreActorTick.AddLambda([](UWorld* W, ELevelTick, float)
		{
			if (G.IsValid() && G->Stage != FState::EStage::Done && W == G->World.Get())
			{
				FeedStick();
			}
		});
		World->GetTimerManager().SetTimer(G->Tick, FTimerDelegate::CreateStatic(&Tick), 1.f / 30.f, true);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAnanseOniniBotCommand(TEXT("Ananse.OniniBotTest"),
	TEXT("Ananse.OniniBotTest [taunt] [wait] [takesig] [quit]: fights Onini in Lvl_Act1_Tano with simulated PS4 input only (left stick, R3, Circle, Square, R2/R1, L2, D-pad). Results: ONINIBOT lines."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bTaunt = Args.ContainsByPredicate([](const FString& A) { return A.Equals(TEXT("taunt"), ESearchCase::IgnoreCase); });
		const bool bQuit = Args.ContainsByPredicate([](const FString& A) { return A.Equals(TEXT("quit"), ESearchCase::IgnoreCase); });
		const bool bWait = Args.ContainsByPredicate([](const FString& A) { return A.Equals(TEXT("wait"), ESearchCase::IgnoreCase); });
		AnanseOniniBot::GTakeSig = Args.ContainsByPredicate([](const FString& A) { return A.Equals(TEXT("takesig"), ESearchCase::IgnoreCase); });
		FTimerHandle Handle;
		World->GetTimerManager().SetTimer(Handle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World), bTaunt, bQuit, bWait]()
		{
			if (UWorld* W = WeakWorld.Get()) { AnanseOniniBot::Run(W, bTaunt, bQuit, bWait); }
		}), 3.0f, false);
	}));

#endif // !UE_BUILD_SHIPPING
