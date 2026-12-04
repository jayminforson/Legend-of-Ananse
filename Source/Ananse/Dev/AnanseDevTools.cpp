// Legend of Ananse
//
// Debug console commands:
//   Ananse.God            toggle Ananse ignoring all damage
//   Ananse.ResetArena     enemies alive at their start spots, pots back, Ananse to a start point
//   Ananse.ShowComposure  toggle Composure bars over every enemy
//   Ananse.PauseAI        toggle freezing the ghosts' AI

#include "AnanseDevTools.h"
#include "Ananse.h"
#include "AnanseAttributeSet.h"
#include "AnanseCharacter.h"
#include "AnanseEnemyBase.h"
#include "AnanseExplosivePot.h"
#include "AnanseGhostAIController.h"
#include "AnanseHUDWidget.h"
#include "AbilitySystemComponent.h"
#include "Engine/World.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerInput.h"
#include "Misc/OutputDevice.h"
#include "Framework/Commands/InputChord.h"
#include "Engine/Engine.h"
#include "TimerManager.h"
#include "EngineUtils.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"

namespace AnanseDev
{
	void ResetArena(UWorld* World)
	{
		if (!World)
		{
			return;
		}
		int32 Enemies = 0, Pots = 0;
		for (TActorIterator<AAnanseEnemyBase> It(World); It; ++It) { It->ResetEnemy(); ++Enemies; }
		for (TActorIterator<AAnanseExplosivePot> It(World); It; ++It) { It->Respawn(); ++Pots; }

		if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
		{
			if (UAbilitySystemComponent* ASC = Ananse->GetAbilitySystemComponent())
			{
				ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute()));
			}
			AGameModeBase* GameMode = World->GetAuthGameMode();
			if (AActor* Start = GameMode ? GameMode->FindPlayerStart(Ananse->GetController()) : nullptr)
			{
				Ananse->TeleportTo(Start->GetActorLocation(), Start->GetActorRotation());
			}
		}
		UE_LOG(LogAnanse, Display, TEXT("Arena reset: %d enemies, %d pots"), Enemies, Pots);
	}

	void PrepareScriptedTest(UWorld* World)
	{
		if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
		{
			if (APlayerController* PC = Cast<APlayerController>(Ananse->GetController()))
			{
				Ananse->DisableInput(PC);
			}
		}
		AAnanseGhostAIController::SetAllGhostsPaused(World, true);
	}
}

#if !UE_BUILD_SHIPPING

static FAutoConsoleCommandWithWorld GAnanseGodCommand(TEXT("Ananse.God"), TEXT("Toggle god mode for Ananse."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
		{
			Ananse->SetGodMode(!Ananse->IsGodMode());
			UE_LOG(LogAnanse, Display, TEXT("God mode %s"), Ananse->IsGodMode() ? TEXT("ON") : TEXT("OFF"));
		}
	}));

static FAutoConsoleCommandWithWorld GAnanseResetArenaCommand(TEXT("Ananse.ResetArena"), TEXT("Reset enemies, pots and Ananse to the arena's start state."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World) { AnanseDev::ResetArena(World); }));

static FAutoConsoleCommandWithWorld GAnanseShowComposureCommand(TEXT("Ananse.ShowComposure"), TEXT("Toggle Composure bars over every enemy."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		UAnanseHUDWidget::bShowAllComposure = !UAnanseHUDWidget::bShowAllComposure;
		UE_LOG(LogAnanse, Display, TEXT("Show Composure %s"), UAnanseHUDWidget::bShowAllComposure ? TEXT("ON") : TEXT("OFF"));
	}));

static FAutoConsoleCommandWithWorld GAnansePauseAICommand(TEXT("Ananse.PauseAI"), TEXT("Toggle freezing all ghost AI."),
	FConsoleCommandWithWorldDelegate::CreateLambda([](UWorld* World)
	{
		bool bAnyRunning = false;
		for (TActorIterator<AAnanseGhostAIController> It(World); It; ++It) { bAnyRunning |= !It->IsAIPaused(); }
		AAnanseGhostAIController::SetAllGhostsPaused(World, bAnyRunning);
		UE_LOG(LogAnanse, Display, TEXT("Ghost AI %s"), bAnyRunning ? TEXT("paused") : TEXT("running"));
	}));

// Ananse.SmokeShot [Delay]: after Delay seconds (default 6) take a screenshot, then quit.
// Used by Tools/smoke-test-mac.sh to catch a packaged build that renders black.
static FAutoConsoleCommandWithWorldAndArgs GAnanseSmokeShotCommand(TEXT("Ananse.SmokeShot"),
	TEXT("Ananse.SmokeShot [DelaySeconds]: screenshot after a delay, then quit (packaged-build smoke test)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const float Delay = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 6.f;
		FTimerHandle ShotHandle;
		World->GetTimerManager().SetTimer(ShotHandle, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]()
		{
			UWorld* W = WeakWorld.Get();
			if (!W)
			{
				return;
			}
			UE_LOG(LogAnanse, Display, TEXT("SMOKESHOT taking screenshot"));
			// HighResShot is handled by the game viewport: send it through the player's console
			if (APlayerController* PC = W->GetFirstPlayerController())
			{
				PC->ConsoleCommand(TEXT("HighResShot 1"), true);
			}
			FTimerHandle QuitHandle;
			W->GetTimerManager().SetTimer(QuitHandle, FTimerDelegate::CreateLambda([]()
			{
				UE_LOG(LogAnanse, Display, TEXT("SMOKESHOT done, quitting"));
				FPlatformMisc::RequestExit(false);
			}), 3.f, false);
		}), FMath::Max(Delay, 0.5f), false);
	}));

// Ananse.InputSelfTest: presses each control's key (and gamepad button) through the player
// controller's real input path - mapping contexts, triggers and bindings - and logs whether the
// action's handler ran (INPUT <Action> lines). Results: INPUTTEST PASS/FAIL lines.
namespace AnanseInputTest
{
	struct FCase { FString Action; FKey Key; };
	static TArray<FCase> Cases;
	static int32 Index = 0;
	static int32 Passed = 0, Failed = 0;
	static bool bQuitWhenDone = false;

	class FInputLogCounter : public FOutputDevice
	{
	public:
		FString Watch;
		int32 Hits = 0;
		virtual void Serialize(const TCHAR* V, ELogVerbosity::Type Verbosity, const FName& Category) override
		{
			if (!Watch.IsEmpty() && FCString::Strstr(V, *Watch)) { ++Hits; }
		}
	};
	static FInputLogCounter* Counter = nullptr;

	static void Step(TWeakObjectPtr<UWorld> WeakWorld)
	{
		UWorld* World = WeakWorld.Get();
		APlayerController* PC = World ? World->GetFirstPlayerController() : nullptr;
		if (!PC || !Counter)
		{
			return;
		}
		if (Index > 0)
		{
			// Judge the previous case
			const FCase& Prev = Cases[Index - 1];
			const bool bOk = Counter->Hits > 0;
			bOk ? ++Passed : ++Failed;
			UE_LOG(LogAnanse, Display, TEXT("INPUTTEST %s: %s via %s"), bOk ? TEXT("PASS") : TEXT("FAIL"), *Prev.Action, *Prev.Key.ToString());
		}
		if (!Cases.IsValidIndex(Index))
		{
			UE_LOG(LogAnanse, Display, TEXT("INPUTTEST DONE: %d passed, %d failed"), Passed, Failed);
			GLog->RemoveOutputDevice(Counter);
			if (bQuitWhenDone && Cases.Num() > 0)
			{
				FPlatformMisc::RequestExit(false);
			}
			return;
		}
		const FCase& Case = Cases[Index++];
		Counter->Watch = FString::Printf(TEXT("INPUT %s"), *Case.Action);
		Counter->Hits = 0;
		const bool bAxis = Case.Key.IsAxis1D();
		// Press, hold for a few frames, release
		PC->InputKey(FInputKeyParams(Case.Key, IE_Pressed, 1.0, Case.Key.IsGamepadKey()));
		if (bAxis)
		{
			PC->InputKey(FInputKeyParams(Case.Key, 1.0, 0.016f, 1, true));
		}
		FTimerHandle Release;
		World->GetTimerManager().SetTimer(Release, FTimerDelegate::CreateLambda([WeakWorld, Key = Case.Key, bAxis]()
		{
			if (UWorld* W = WeakWorld.Get())
			{
				if (APlayerController* P = W->GetFirstPlayerController())
				{
					if (bAxis) { P->InputKey(FInputKeyParams(Key, 0.0, 0.016f, 1, true)); }
					P->InputKey(FInputKeyParams(Key, IE_Released, 0.0, Key.IsGamepadKey()));
				}
			}
		}), 0.2f, false);
		FTimerHandle Next;
		World->GetTimerManager().SetTimer(Next, FTimerDelegate::CreateLambda([WeakWorld]() { Step(WeakWorld); }), 0.9f, false);
	}
}

static FAutoConsoleCommandWithWorldAndArgs GAnanseInputSelfTestCommand(TEXT("Ananse.InputSelfTest"),
	TEXT("Ananse.InputSelfTest [quit]: press every mapped control (keyboard, mouse, gamepad) through the real input path and check each action fires."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		using namespace AnanseInputTest;
		Cases.Reset();
		bQuitWhenDone = Args.Contains(TEXT("quit"));
		if (const AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(World, 0)))
		{
			for (const TPair<FString, FKey>& Binding : Ananse->GetButtonBindingsForTest())
			{
				Cases.Add({ Binding.Key, Binding.Value });
			}
		}
		UE_LOG(LogAnanse, Display, TEXT("INPUTTEST %d controls to check"), Cases.Num());
		Index = Passed = Failed = 0;
		if (!Counter)
		{
			Counter = new FInputLogCounter();
		}
		GLog->AddOutputDevice(Counter);
		FTimerHandle Start;
		World->GetTimerManager().SetTimer(Start, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World)]() { Step(WeakWorld); }), 2.f, false);
	}));

#endif // !UE_BUILD_SHIPPING
