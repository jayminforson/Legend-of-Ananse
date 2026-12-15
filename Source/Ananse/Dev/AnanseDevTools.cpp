// Legend of Ananse
//
// Debug console commands:
//   Ananse.God            toggle Ananse ignoring all damage
//   Ananse.ResetArena     enemies alive at their start spots, pots back, Ananse to a start point
//   Ananse.ShowComposure  toggle Composure bars over every enemy
//   Ananse.PauseAI        toggle freezing the ghosts' AI

#include "AnanseDevTools.h"
#include "Containers/Ticker.h"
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

// Ananse.FpsProbe [Seconds] [quit]: samples frame times for Seconds (default 20) after a 5 s settle,
// logs "FPSPROBE min/avg/p5" and optionally quits. Used to check the packaged build on Low.
static FAutoConsoleCommandWithWorldAndArgs GAnanseFpsProbeCommand(TEXT("Ananse.FpsProbe"),
	TEXT("Ananse.FpsProbe [Seconds] [quit]: log min/average/5th-percentile fps over Seconds after a 5 s settle."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const float Seconds = Args.Num() > 0 ? FCString::Atof(*Args[0]) : 20.f;
		const bool bQuit = Args.Num() > 1 && Args[1].Equals(TEXT("quit"), ESearchCase::IgnoreCase);
		TSharedRef<TArray<float>> Samples = MakeShared<TArray<float>>();
		TSharedRef<double> Start = MakeShared<double>(FPlatformTime::Seconds() + 5.0);
		TSharedRef<FTSTicker::FDelegateHandle> Handle = MakeShared<FTSTicker::FDelegateHandle>();
		*Handle = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([Samples, Start, Seconds, bQuit, Handle](float Dt)
		{
			const double Now = FPlatformTime::Seconds();
			if (Now < *Start)
			{
				return true;
			}
			Samples->Add(Dt);
			if (Now < *Start + Seconds)
			{
				return true;
			}
			TArray<float> Sorted = *Samples;
			Sorted.Sort();
			double Sum = 0.0;
			for (float S : Sorted) { Sum += S; }
			const float Avg = Sorted.Num() / FMath::Max(Sum, 0.001);
			const float Min = 1.f / FMath::Max(Sorted.Last(), 0.0001f);
			const float P5 = 1.f / FMath::Max(Sorted[FMath::Clamp(int32(Sorted.Num() * 0.95f), 0, Sorted.Num() - 1)], 0.0001f);
			UE_LOG(LogAnanse, Display, TEXT("FPSPROBE frames %d: avg %.1f fps, 5th percentile %.1f fps, worst frame %.1f fps"), Sorted.Num(), Avg, P5, Min);
			if (bQuit)
			{
				FPlatformMisc::RequestExit(false);
			}
			return false;
		}));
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

#if !UE_BUILD_SHIPPING
#include "AnansePlayerController.h"
#include "AnansePauseMenuWidget.h"

// Ananse.UIShots [quit]: screenshots of the start menu, the pause menu, Settings and the HUD
// (Ananse a little hurt, some Wake) for before / after comparisons. Saved/Screenshots, with the UI.
static FAutoConsoleCommandWithWorldAndArgs GAnanseUIShotsCommand(TEXT("Ananse.UIShots"),
	TEXT("Ananse.UIShots [quit]: screenshots of the start menu, pause menu, Settings and HUD (UISHOT lines)."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		TWeakObjectPtr<UWorld> WeakWorld(World);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, bQuit, T = 0.f, Stage = 0](float Dt) mutable
		{
			UWorld* W = WeakWorld.Get();
			AAnansePlayerController* PC = W ? Cast<AAnansePlayerController>(W->GetFirstPlayerController()) : nullptr;
			T += Dt;
			if (!PC) { return T < 30.f; } // the player isn't in yet
			auto Shot = [PC](const TCHAR* Name) { UE_LOG(LogAnanse, Display, TEXT("UISHOT %s"), Name); PC->ConsoleCommand(TEXT("shot showui"), true); };
			const float Times[] = { 2.f, 3.5f, 4.5f, 6.f, 7.f, 8.5f, 9.5f, 11.f, 12.f, 13.5f, 14.5f, 16.f, 17.f, 18.5f, 19.5f, 21.f, 22.5f };
			if (Stage >= UE_ARRAY_COUNT(Times) || T < Times[Stage]) { return true; }
			switch (Stage++)
			{
			case 0: PC->OpenMainMenu(true); break;
			case 1: Shot(TEXT("start-menu")); break;
			case 2: PC->SetPauseMenuOpen(false); PC->SetPauseMenuOpen(true); break;
			case 3: Shot(TEXT("pause-menu")); break;
			case 4: if (UAnansePauseMenuWidget* M = PC->GetMenu()) { M->ShowPage(EAnanseMenuPage::Settings); } break;
			case 5: Shot(TEXT("settings")); break;
			case 6: if (UAnansePauseMenuWidget* M = PC->GetMenu()) { M->ShowPage(EAnanseMenuPage::SkillWeb); } break;
			case 7: Shot(TEXT("skill-web")); break;
			case 8: if (UAnansePauseMenuWidget* M = PC->GetMenu()) { M->ShowPage(EAnanseMenuPage::Inventory); } break;
			case 9: Shot(TEXT("inventory")); break;
			case 10: if (UAnansePauseMenuWidget* M = PC->GetMenu()) { M->ShowPage(EAnanseMenuPage::Map); } break;
			case 11: Shot(TEXT("map")); break;
			case 12: if (UAnansePauseMenuWidget* M = PC->GetMenu()) { M->ShowPage(EAnanseMenuPage::Journal); } break;
			case 13: Shot(TEXT("journal")); break;
			case 14:
				PC->SetPauseMenuOpen(false);
				if (APawn* Pawn = PC->GetPawn()) { PC->SetControlRotation(FRotator(-12.f, Pawn->GetActorRotation().Yaw, 0.f)); }
				if (AAnanseCharacter* A = Cast<AAnanseCharacter>(PC->GetPawn()))
				{
					UAbilitySystemComponent* ASC = A->GetAbilitySystemComponent();
					ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute()) * 0.62f);
					ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetWakeAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxWakeAttribute()) * 0.7f);
				}
				break;
			case 15: Shot(TEXT("hud")); break;
			default:
				if (bQuit) { FPlatformMisc::RequestExit(false); }
				return false;
			}
			return true;
		}));
	}));
#endif

#if !UE_BUILD_SHIPPING
#include "AnanseStoryFigure.h"
#include "Engine/DirectionalLight.h"
#include "AnanseHungryGhost.h"
#include "AnanseGraveKeeper.h"
#include "AnanseOwuoHerald.h"
#include "AnanseOnini.h"
#include "AnanseRiverSpirit.h"

// Ananse.CastShots [quit]: a screenshot of each character, one at a time, 3.5 m in front of the camera
// (and Ananse himself, from the front), to compare with the reference images. CASTSHOT lines.
static FAutoConsoleCommandWithWorldAndArgs GAnanseCastShotsCommand(TEXT("Ananse.CastShots"),
	TEXT("Ananse.CastShots [quit]: one screenshot per character for comparing with the references."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		float Near = 260.f; // camera distance; a number argument comes closer, for checking hand props
		for (const FString& A : Args) { if (A.IsNumeric()) { Near = FCString::Atof(*A); } }
		struct FShot { FString Name; TFunction<AActor*(UWorld*, const FVector&, const FRotator&)> Make; };
		auto Figure = [](EAnanseFigureKind Kind) { return [Kind](UWorld* W, const FVector& L, const FRotator& R) -> AActor*
			{
				FActorSpawnParameters P; P.bDeferConstruction = true; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AAnanseStoryFigure* F = W->SpawnActor<AAnanseStoryFigure>(AAnanseStoryFigure::StaticClass(), L - FVector(0.f, 0.f, 96.f), R, P);
				if (F) { F->Figure = Kind; F->FinishSpawning(FTransform(R, L - FVector(0.f, 0.f, 96.f))); }
				return F;
			}; };
		auto Enemy = [](UClass* C) { return [C](UWorld* W, const FVector& L, const FRotator& R) -> AActor*
			{
				FActorSpawnParameters P; P.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
				AActor* A = W->SpawnActor<AActor>(C, L + FVector(0.f, 0.f, 20.f), R, P);
				if (APawn* Pawn = Cast<APawn>(A)) { if (AController* Ctl = Pawn->GetController()) { Ctl->UnPossess(); } }
				return A;
			}; };
		TSharedRef<TArray<FShot>> Shots = MakeShared<TArray<FShot>>(TArray<FShot>{
			{ TEXT("Ananse"), nullptr },
			{ TEXT("Ntikuma"), Figure(EAnanseFigureKind::Ntikuma) },
			{ TEXT("OkonoreYaa"), Figure(EAnanseFigureKind::OkonoreYaa) },
			{ TEXT("YaNsia"), Figure(EAnanseFigureKind::YaNsia) },
			{ TEXT("Owuo"), Figure(EAnanseFigureKind::Owuo) },
			{ TEXT("OwuoHerald"), Enemy(AAnanseOwuoHerald::StaticClass()) },
			{ TEXT("OwuoHunter"), Figure(EAnanseFigureKind::OwuoHunter) },
			{ TEXT("HungryGhost"), Enemy(AAnanseHungryGhost::StaticClass()) },
			{ TEXT("GraveKeeper"), Enemy(AAnanseGraveKeeper::StaticClass()) },
			{ TEXT("RiverSpirit"), Enemy(AAnanseRiverSpirit::StaticClass()) },
			{ TEXT("OniniBrood"), Enemy(AAnanseYoungSnake::StaticClass()) },
			{ TEXT("Onini"), Enemy(AAnanseOnini::StaticClass()) } });
		// Any other word picks characters by name: "Ananse.CastShots 600 Onini quit"
		TArray<FString> Only;
		for (const FString& A : Args) { if (!A.IsNumeric() && A != TEXT("quit")) { Only.Add(A); } }
		if (Only.Num() > 0) { Shots->RemoveAll([&Only](const FShot& S) { return !Only.Contains(S.Name); }); }
		TWeakObjectPtr<UWorld> WeakWorld(World);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, Shots, bQuit, Near, T = 0.f, Index = 0, Phase = 0, Current = TWeakObjectPtr<AActor>()](float Dt) mutable
		{
			UWorld* W = WeakWorld.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			APawn* Me = PC ? PC->GetPawn() : nullptr;
			T += Dt;
			if (!Me) { return T < 30.f; }
			if (T < 3.f) { return true; }
			if (Index >= Shots->Num())
			{
				if (bQuit) { FPlatformMisc::RequestExit(false); }
				return false;
			}
			FShot& S = (*Shots)[Index];
			// Shoot with the sun behind the camera, so the characters are lit from the front
			float SunYaw = Me->GetActorRotation().Yaw;
			for (TActorIterator<ADirectionalLight> L(W); L; ++L) { SunYaw = L->GetActorForwardVector().Rotation().Yaw; }
			const FRotator Yaw(0.f, SunYaw, 0.f);
			if (Phase == 0)
			{
				Me->SetActorHiddenInGame(S.Make != nullptr); // out of the way for the others
				if (S.Make)
				{
					PC->SetControlRotation(FRotator(-6.f, Yaw.Yaw, 0.f));
					const FVector Front = Me->GetActorLocation() + Yaw.Vector() * Near;
					Current = S.Make(W, Front, FRotator(0.f, Yaw.Yaw + 180.f, 0.f));
				}
				else
				{
					Me->SetActorRotation(FRotator(0.f, Yaw.Yaw + 180.f, 0.f)); // Ananse faces the light, the camera behind it
					PC->SetControlRotation(FRotator(-6.f, Yaw.Yaw, 0.f));
				}
				Phase = 1; T = 3.f;
			}
			else if (Phase == 1 && T > 4.5f)
			{
				UE_LOG(LogAnanse, Display, TEXT("CASTSHOT %s"), *S.Name);
				PC->ConsoleCommand(TEXT("shot"), true);
				Phase = 2;
			}
			else if (Phase == 2 && T > 5.2f)
			{
				if (Current.IsValid()) { Current->Destroy(); }
				Current = nullptr;
				Phase = 0; ++Index; T = 3.f;
			}
			return true;
		}));
	}));
#endif

#if !UE_BUILD_SHIPPING
#include "Engine/PostProcessVolume.h"
// Ananse.ExposureSweep [quit]: screenshots at fixed exposures EV100 0..7 through the map's PostProcess_Look volume (EXPOSURE lines)
static FAutoConsoleCommandWithWorldAndArgs GAnanseExposureSweepCommand(TEXT("Ananse.ExposureSweep"),
	TEXT("Ananse.ExposureSweep [quit]: screenshots at fixed exposure EV100 0..7, to tune the PostProcessVolume."),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		TWeakObjectPtr<UWorld> WeakWorld(World);
		FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda([WeakWorld, bQuit, T = 0.f, Step = 0](float Dt) mutable
		{
			UWorld* W = WeakWorld.Get();
			APlayerController* PC = W ? W->GetFirstPlayerController() : nullptr;
			T += Dt;
			if (!PC || !PC->GetPawn()) { return T < 30.f; }
			if (T < 3.f + Step * 1.5f) { return true; }
			if (Step >= 16) { if (bQuit) { FPlatformMisc::RequestExit(false); } return false; }
			const float EV = (Step / 2) * 1.f;
			if (Step % 2 == 0)
			{
				for (TActorIterator<APostProcessVolume> It(W); It; ++It)
				{
					It->Settings.bOverride_AutoExposureMinBrightness = It->Settings.bOverride_AutoExposureMaxBrightness = true;
					It->Settings.AutoExposureMinBrightness = It->Settings.AutoExposureMaxBrightness = EV;
				}
			}
			else
			{
				UE_LOG(LogAnanse, Display, TEXT("EXPOSURE shot at EV %.0f"), EV);
				PC->ConsoleCommand(TEXT("shot"), true);
			}
			++Step;
			return true;
		}));
	}));
#endif

#include "GameFramework/SpringArmComponent.h"
#include "Camera/CameraComponent.h"

// Ananse.BossCamTest: stand Ananse so his camera would sit inside the nearest big boss's body; check it does with
// Ananse.BossCamera 0 (the check works) and that with Ananse.BossCamera 1 the camera lifts out of it. BOSSCAM lines.
static FAutoConsoleCommandWithWorldAndArgs GAnanseBossCamTestCommand(TEXT("Ananse.BossCamTest"),
	TEXT("Ananse.BossCamTest [Onini|Herald|Odenkyem] [quit]: puts the camera inside the nearest big boss, then checks the boss camera lifts it out"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		const bool bQuit = Args.Contains(TEXT("quit"));
		FString Want;
		for (const FString& A : Args) { if (A != TEXT("quit")) { Want = A; } }
		FTimerHandle H;
		World->GetTimerManager().SetTimer(H, FTimerDelegate::CreateLambda([WeakWorld = TWeakObjectPtr<UWorld>(World), bQuit, Want]()
		{
			UWorld* W = WeakWorld.Get();
			AAnanseCharacter* P = W ? Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)) : nullptr;
			AAnanseEnemyBase* Boss = nullptr;
			for (TActorIterator<AAnanseEnemyBase> It(W); P && It; ++It)
			{
				if (It->CameraBodyRadius > 0.f && !It->IsHidden() && (Want.IsEmpty() || It->GetName().Contains(Want)) && (!Boss || FVector::Dist(It->GetActorLocation(), P->GetActorLocation()) < FVector::Dist(Boss->GetActorLocation(), P->GetActorLocation()))) { Boss = *It; }
			}
			USkeletalMeshComponent* Mesh = nullptr;
			if (Boss)
			{
				TInlineComponentArray<USkeletalMeshComponent*> Meshes(Boss);
				for (USkeletalMeshComponent* M : Meshes) { if (M->IsVisible() && M->GetSkeletalMeshAsset()) { Mesh = M; } }
			}
			if (!Mesh)
			{
				UE_LOG(LogAnanse, Display, TEXT("BOSSCAM FAIL: no big boss with a visible body near Ananse"));
				return;
			}
			AAnanseGhostAIController::SetAllGhostsPaused(W, true);
			IConsoleManager::Get().FindConsoleVariable(TEXT("Ananse.BossCamera"))->Set(0);
			// The bone nearest camera height off the ground
			const float CamZ = P->GetActorLocation().Z + 60.f;
			FVector B = Boss->GetActorLocation();
			float Best = TNumericLimits<float>::Max();
			for (int32 i = 0; i < Mesh->GetNumBones(); ++i)
			{
				const FVector L = Mesh->GetBoneLocation(Mesh->GetBoneName(i));
				if (FMath::Abs(L.Z - CamZ) < Best) { Best = FMath::Abs(L.Z - CamZ); B = L; }
			}
			FVector Away = P->GetActorLocation() - Boss->GetActorLocation();
			Away.Z = 0.f;
			Away = Away.GetSafeNormal();
			if (Away.IsNearlyZero()) { Away = FVector::ForwardVector; }
			const float Arm = P->GetBaseArmLength();
			P->SetGodMode(true);
			P->SetActorLocation(FVector(B.X, B.Y, P->GetActorLocation().Z) + Away * Arm, false, nullptr, ETeleportType::TeleportPhysics);
			P->GetController()->SetControlRotation(Away.Rotation());
			UE_LOG(LogAnanse, Display, TEXT("BOSSCAM INFO: %s, bone at %s, Ananse at %s"), *Boss->GetName(), *B.ToCompactString(), *P->GetActorLocation().ToCompactString());

			FTimerHandle H2;
			W->GetTimerManager().SetTimer(H2, FTimerDelegate::CreateLambda([WeakWorld, bQuit]()
			{
				UWorld* W = WeakWorld.Get();
				AAnanseCharacter* P = W ? Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)) : nullptr;
				if (!P) { return; }
				const bool bOffInside = P->IsAnanseHiddenByBoss();
				UE_LOG(LogAnanse, Display, TEXT("BOSSCAM %s: boss camera off: the body hides Ananse from the camera (the check sees it; camera inside %d)"), bOffInside ? TEXT("PASS") : TEXT("FAIL"), P->IsCameraInsideBoss() ? 1 : 0);
				Cast<APlayerController>(P->GetController())->ConsoleCommand(TEXT("shot showui"), true);
				IConsoleManager::Get().FindConsoleVariable(TEXT("Ananse.BossCamera"))->Set(1);
				FTimerHandle H3;
				W->GetTimerManager().SetTimer(H3, FTimerDelegate::CreateLambda([WeakWorld, bQuit]()
				{
					UWorld* W = WeakWorld.Get();
					AAnanseCharacter* P = W ? Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(W, 0)) : nullptr;
					if (!P) { return; }
					const bool bOnInside = P->IsAnanseHiddenByBoss();
					FVector2D Screen;
					int32 VX = 0, VY = 0;
					APlayerController* PCtrl = Cast<APlayerController>(P->GetController());
					PCtrl->GetViewportSize(VX, VY);
					const bool bOnScreen = PCtrl->ProjectWorldLocationToScreen(P->GetActorLocation(), Screen) && Screen.X > 0 && Screen.Y > 0 && Screen.X < VX && Screen.Y < VY;
					UE_LOG(LogAnanse, Display, TEXT("BOSSCAM %s: Ananse is in the frame (%.0f, %.0f of %d x %d)"), bOnScreen ? TEXT("PASS") : TEXT("FAIL"), Screen.X, Screen.Y, VX, VY);
					UE_LOG(LogAnanse, Display, TEXT("BOSSCAM %s: boss camera on: the camera comes in front of the body and sees Ananse (arm %.0f)"), !bOnInside ? TEXT("PASS") : TEXT("FAIL"), P->GetCameraBoom()->TargetArmLength);
					Cast<APlayerController>(P->GetController())->ConsoleCommand(TEXT("shot showui"), true);
					FTimerHandle H4;
					W->GetTimerManager().SetTimer(H4, FTimerDelegate::CreateLambda([WeakWorld, bQuit]()
					{
						UE_LOG(LogAnanse, Display, TEXT("BOSSCAM DONE"));
						if (bQuit && WeakWorld.IsValid()) { if (APlayerController* PC = WeakWorld->GetFirstPlayerController()) { PC->ConsoleCommand(TEXT("quit")); } }
					}), 1.0f, false);
				}), 2.5f, false);
			}), 1.5f, false);
		}), 4.0f, false);
	}));
