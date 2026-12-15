// Legend of Ananse
// Ananse.ComboTest [quit]: plays every branch of the staff combo table (AnanseCombo) through the real pad input path
// (Square, Triangle, Cross, Circle on the player controller) against a training dummy, and checks that each branch
// ends in the right move and that the move lands. Logs COMBOTEST PASS/FAIL lines and COMBOTEST DONE.

#if !UE_BUILD_SHIPPING

#include "CoreMinimal.h"
#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseCombo.h"
#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"

namespace AnanseComboTest
{
	struct FBranch { const TCHAR* Expect; TArray<FKey> Keys; };
	struct FState
	{
		TWeakObjectPtr<UWorld> World;
		TWeakObjectPtr<AAnanseCharacter> Player;
		TWeakObjectPtr<AAnanseTrainingDummy> Dummy;
		TArray<FBranch> Branches;
		int32 Branch = 0, Key = 0, Passed = 0, Failed = 0;
		float T = 0.f, Next = 2.f;
		TArray<FKey> ToRelease;
		bool bQuit = false;
		FVector Home = FVector::ZeroVector;
	};
	static TSharedPtr<FState> G;

	static APlayerController* Pad() { return G->Player.IsValid() ? Cast<APlayerController>(G->Player->GetController()) : nullptr; }

	static void Check(bool bOk, const FString& What)
	{
		bOk ? ++G->Passed : ++G->Failed;
		UE_LOG(LogAnanse, Display, TEXT("COMBOTEST %s: %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *What);
	}

	static void Press(const FKey& Key)
	{
		if (APlayerController* P = Pad())
		{
			P->InputKey(FInputKeyParams(Key, IE_Pressed, 1.0, true));
			G->ToRelease.Add(Key);
		}
	}

	/** Fresh dummy and player for each branch: full Health and Composure, Ananse back in place facing it */
	static void Reset()
	{
		AAnanseCharacter* P = G->Player.Get();
		AAnanseTrainingDummy* D = G->Dummy.Get();
		if (!P || !D)
		{
			return;
		}
		D->ResetEnemy();
		if (UAbilitySystemComponent* ASC = D->GetAbilitySystemComponent())
		{
			ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), 100000.f);
			ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 100000.f);
		}
		D->SetActorLocation(G->Home + P->GetActorForwardVector() * 150.f + FVector(0.f, 0.f, 10.f));
		P->SetActorLocation(G->Home);
		FVector To = D->GetActorLocation() - P->GetActorLocation();
		To.Z = 0.f;
		P->SetActorRotation(To.Rotation());
		if (APlayerController* PC = Pad())
		{
			PC->SetControlRotation(To.Rotation());
		}
		P->LastMoveId.Reset();
		P->LastMeleeHits = 0;
	}

	static bool Tick(float Dt)
	{
		UWorld* W = G->World.Get();
		if (!W)
		{
			return false;
		}
		for (const FKey& K : G->ToRelease)
		{
			if (APlayerController* P = Pad()) { P->InputKey(FInputKeyParams(K, IE_Released, 0.0, true)); }
		}
		G->ToRelease.Reset();
		G->T += Dt;
		if (G->T < G->Next)
		{
			return true;
		}

		if (!G->Player.IsValid())
		{
			G->Player = W->GetFirstPlayerController() ? Cast<AAnanseCharacter>(W->GetFirstPlayerController()->GetPawn()) : nullptr;
			if (!G->Player.IsValid())
			{
				G->Next = G->T + 0.5f;
				return G->T < 20.f;
			}
			G->Home = G->Player->GetActorLocation();
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			G->Dummy = W->SpawnActor<AAnanseTrainingDummy>(AAnanseTrainingDummy::StaticClass(), G->Home + G->Player->GetActorForwardVector() * 150.f, FRotator::ZeroRotator, Params);
			Check(G->Dummy.IsValid(), TEXT("training dummy spawned"));
			Reset();
			G->Next = G->T + 1.f;
			return true;
		}

		if (G->Branch >= G->Branches.Num())
		{
			UE_LOG(LogAnanse, Display, TEXT("COMBOTEST DONE: %d passed, %d failed"), G->Passed, G->Failed);
			if (G->bQuit) { FPlatformMisc::RequestExit(false); }
			return false;
		}

		const FBranch& B = G->Branches[G->Branch];
		if (G->Key < B.Keys.Num())
		{
			const FKey Key = B.Keys[G->Key++];
			Press(Key);
			// Jump needs a moment to leave the ground; the slip and heavies their cooldowns; lights chain inside the window
			G->Next = G->T + (Key == EKeys::Gamepad_FaceButton_Bottom ? 0.28f : Key == EKeys::Gamepad_FaceButton_Right ? 0.35f : 0.36f);
			return true;
		}

		AAnanseCharacter* P = G->Player.Get();
		const FAnanseComboMove* Want = nullptr;
		for (const FAnanseComboMove& M : AnanseCombo::All()) { if (FCString::Strcmp(M.Id, B.Expect) == 0) { Want = &M; } }
		Check(P && P->LastMoveId == B.Expect, FString::Printf(TEXT("%s (%s) via %s: got %s"), B.Expect, Want ? Want->Name : TEXT("?"), Want ? Want->Pad : TEXT("?"), P ? *P->LastMoveId : TEXT("no player")));
		Check(P && P->LastMeleeHits >= 1, FString::Printf(TEXT("%s lands on the dummy (%d hit)"), B.Expect, P ? P->LastMeleeHits : 0));
		++G->Branch;
		G->Key = 0;
		G->Next = G->T + 1.4f; // past the combo window, so the next branch starts a fresh string
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([](float) { if (G.IsValid()) { Reset(); } return false; }), 1.1f);
		return true;
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAnanseComboTestCommand(TEXT("Ananse.ComboTest"),
	TEXT("Ananse.ComboTest [quit]: plays every staff combo branch through the pad and checks each move and hit"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		using namespace AnanseComboTest;
		G = MakeShared<FState>();
		G->World = World;
		G->bQuit = Args.Contains(TEXT("quit"));
		const FKey Sq = EKeys::Gamepad_FaceButton_Left, Tri = EKeys::Gamepad_FaceButton_Top;
		const FKey Cross = EKeys::Gamepad_FaceButton_Bottom, Circle = EKeys::Gamepad_FaceButton_Right;
		G->Branches = {
			{ TEXT("L1"), { Sq } }, { TEXT("L2"), { Sq, Sq } }, { TEXT("L3"), { Sq, Sq, Sq } }, { TEXT("L4"), { Sq, Sq, Sq, Sq } },
			{ TEXT("H0"), { Tri } }, { TEXT("H1"), { Sq, Tri } }, { TEXT("H2"), { Sq, Sq, Tri } }, { TEXT("H3"), { Sq, Sq, Sq, Tri } },
			{ TEXT("H4"), { Sq, Sq, Sq, Sq, Tri } }, { TEXT("A1"), { Cross, Sq } }, { TEXT("A2"), { Cross, Tri } }, { TEXT("K1"), { Circle, Sq } },
		};
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateStatic(&AnanseComboTest::Tick));
	}));

#endif
