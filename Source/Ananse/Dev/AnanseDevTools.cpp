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

#endif // !UE_BUILD_SHIPPING
