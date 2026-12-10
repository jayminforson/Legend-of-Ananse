// Copyright Epic Games, Inc. All Rights Reserved.


#include "AnansePlayerController.h"
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"
#include "Blueprint/UserWidget.h"
#include "Ananse.h"
#include "InputKeyEventArgs.h"
#include "HAL/IConsoleManager.h"
#include "AnanseHUDWidget.h"
#include "AnansePauseMenuWidget.h"
#include "AnanseSettings.h"
#include "AnanseEnemyBase.h"
#include "EngineUtils.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/CommandLine.h"
#include "GameFramework/GameModeBase.h"
#include "TimerManager.h"
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Widgets/Input/SVirtualJoystick.h"

bool AAnansePlayerController::bMainMenuShownThisRun = false;

void AAnansePlayerController::BeginPlay()
{
	Super::BeginPlay();

	// The main menu: once at launch (not when a test drives the game: -ExecCmds, unless -menu),
	// and whenever "Main menu" reloads the first map with ?menu=1
	if (IsLocalPlayerController() && GetWorld()->IsGameWorld())
	{
		const TCHAR* Cmd = FCommandLine::Get();
		const AGameModeBase* GM = GetWorld()->GetAuthGameMode();
		const bool bAsked = GM && UGameplayStatics::HasOption(GM->OptionsString, TEXT("menu"));
		const bool bLaunch = !bMainMenuShownThisRun && !FParse::Param(Cmd, TEXT("nomenu"))
			&& (FParse::Param(Cmd, TEXT("menu")) || !FCString::Stristr(Cmd, TEXT("ExecCmds")));
		if (bAsked || bLaunch)
		{
			bMainMenuShownThisRun = true;
			const bool bFresh = !bAsked;
			FTimerHandle H;
			GetWorldTimerManager().SetTimer(H, FTimerDelegate::CreateWeakLambda(this, [this, bFresh]() { OpenMainMenu(bFresh); }), 0.05f, false);
		}
		bMainMenuShownThisRun = true;
	}

	// Ananse's HUD
	if (IsLocalPlayerController())
	{
		UClass* WidgetClass = HUDWidgetClass ? HUDWidgetClass.Get() : UAnanseHUDWidget::StaticClass();
		HUDWidget = CreateWidget<UUserWidget>(this, WidgetClass);
		if (HUDWidget)
		{
			HUDWidget->AddToPlayerScreen(1);
		}
	}

	// only spawn touch controls on local player controllers
	if (ShouldUseTouchControls() && IsLocalPlayerController())
	{
		// spawn the mobile controls widget
		MobileControlsWidget = CreateWidget<UUserWidget>(this, MobileControlsWidgetClass);

		if (MobileControlsWidget)
		{
			// add the controls to the player screen
			MobileControlsWidget->AddToPlayerScreen(0);

		} else {

			UE_LOG(LogAnanse, Error, TEXT("Could not spawn mobile controls widget."));

		}

	}
}

void AAnansePlayerController::SetupInputComponent()
{
	Super::SetupInputComponent();

	// Pause menu: Esc / P / gamepad Start, also works while paused
	if (IsLocalPlayerController())
	{
		PauseAction = NewObject<UInputAction>(this, TEXT("IA_Pause_Default"), RF_Transient);
		PauseAction->ValueType = EInputActionValueType::Boolean;
		PauseAction->bTriggerWhenPaused = true;
		MenuMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_Menu_Default"), RF_Transient);
		MenuMappingContext->MapKey(PauseAction, EKeys::Escape);
		MenuMappingContext->MapKey(PauseAction, EKeys::P);
		MenuMappingContext->MapKey(PauseAction, EKeys::Gamepad_Special_Right);
		if (UEnhancedInputComponent* EIC = Cast<UEnhancedInputComponent>(InputComponent))
		{
			EIC->BindAction(PauseAction, ETriggerEvent::Started, this, &AAnansePlayerController::TogglePauseMenu);
		}
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			Subsystem->AddMappingContext(MenuMappingContext, 5);
		}
	}

	// only add IMCs for local player controllers
	if (IsLocalPlayerController())
	{
		// Add Input Mapping Contexts
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
		{
			for (UInputMappingContext* CurrentContext : DefaultMappingContexts)
			{
				Subsystem->AddMappingContext(CurrentContext, 0);
			}

			// only add these IMCs if we're not using mobile touch input
			if (!ShouldUseTouchControls())
			{
				for (UInputMappingContext* CurrentContext : MobileExcludedMappingContexts)
				{
					Subsystem->AddMappingContext(CurrentContext, 0);
				}
			}
		}
	}
}

void AAnansePlayerController::TogglePauseMenu()
{
	SetPauseMenuOpen(!IsPauseMenuOpen());
}

bool AAnansePlayerController::IsPauseMenuOpen() const
{
	return PauseMenu && PauseMenu->IsInViewport();
}

void AAnansePlayerController::SetPauseMenuOpen(bool bOpen)
{
	if (bOpen == IsPauseMenuOpen())
	{
		return;
	}
	if (bOpen)
	{
		if (!PauseMenu)
		{
			PauseMenu = CreateWidget<UAnansePauseMenuWidget>(this, UAnansePauseMenuWidget::StaticClass());
		}
		PauseMenu->bMainMenu = false;
		PauseMenu->AddToViewport(50);
		if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::Collapsed); } // the menus stand alone
		PauseMenu->ShowPage(EAnanseMenuPage::Pause);
		SetPause(true);
		// UI only while paused: the d-pad / stick move between buttons, Cross presses, the menu handles Circle / Options / Esc
		FInputModeUIOnly Mode;
		Mode.SetWidgetToFocus(PauseMenu->TakeWidget());
		Mode.SetLockMouseToViewportBehavior(EMouseLockMode::DoNotLock);
		SetInputMode(Mode);
		SetShowMouseCursor(true);
		PauseMenu->FocusFirstButton(this);
	}
	else
	{
		PauseMenu->RemoveFromParent();
		if (HUDWidget) { HUDWidget->SetVisibility(ESlateVisibility::HitTestInvisible); }
		SetPause(false);
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

UAnansePauseMenuWidget* AAnansePlayerController::GetMenu() const
{
	return IsPauseMenuOpen() ? PauseMenu.Get() : nullptr;
}

void AAnansePlayerController::OpenMainMenu(bool bFreshStart)
{
	if (IsPauseMenuOpen())
	{
		SetPauseMenuOpen(false);
	}
	SetPauseMenuOpen(true);
	PauseMenu->bMainMenu = true;
	PauseMenu->bFreshStart = bFreshStart;
	PauseMenu->ShowPage(EAnanseMenuPage::Main);
	UE_LOG(LogAnanse, Log, TEXT("MENU main menu open"));
}

static TArray<TPair<FText, FText>> GJournal;

const TArray<TPair<FText, FText>>& AAnansePlayerController::GetJournal()
{
	return GJournal;
}

void AAnansePlayerController::ShowTextCard(const FText& Title, const FText& Body, float Duration)
{
	if (!Title.IsEmpty() && (GJournal.Num() == 0 || !GJournal.Last().Key.EqualTo(Title)))
	{
		GJournal.Add(TPair<FText, FText>(Title, Body));
	}
	CardTitle = Title;
	CardBody = Body;
	CardTimeLeft = Duration > 0.f ? Duration : TNumericLimits<float>::Max();
}

void AAnansePlayerController::ShowAreaBanner(const FText& AreaName)
{
	AreaBanner = AreaName;
	AreaBannerTime = GetWorld()->GetRealTimeSeconds();
}

float AAnansePlayerController::GetAreaBannerAlpha() const
{
	const double Age = GetWorld()->GetRealTimeSeconds() - AreaBannerTime;
	if (AreaBanner.IsEmpty() || Age > 4.5)
	{
		return 0.f;
	}
	return (float)FMath::Clamp(FMath::Min(Age / 0.5, (4.5 - Age) / 1.0), 0.0, 1.0);
}

void AAnansePlayerController::ShowPrompt(const FText& Text, float Duration)
{
	PromptText = Text;
	PromptTimeLeft = Duration > 0.f ? Duration : TNumericLimits<float>::Max();
}

void AAnansePlayerController::ShowSubtitle(const FText& Speaker, const FText& Line, float Duration)
{
	SubtitleSpeaker = Speaker;
	SubtitleLine = Line;
	SubtitleTimeLeft = Duration > 0.f ? Duration : 4.f;
	UE_LOG(LogAnanse, Log, TEXT("SUBTITLE %s: %s"), *Speaker.ToString(), *Line.ToString());
}

void AAnansePlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	// The first time an enemy breaks near Ananse: what Twist is, once
	if (!AnanseSettings::Get().bSeenTwistTip && CardTitle.IsEmpty() && GetPawn() && !IsPauseMenuOpen())
	{
		for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
		{
			if (It->bTwistable && It->IsOpenToTwist() && !It->IsDefeated() && FVector::Dist(It->GetActorLocation(), GetPawn()->GetActorLocation()) < 1800.f)
			{
				AnanseSettings::Get().bSeenTwistTip = true;
				AnanseSettings::Save();
				ShowTextCard(NSLOCTEXT("Ananse", "TwistTipTitle", "Broken! Now Twist it (Triangle / V)"),
					NSLOCTEXT("Ananse", "TwistTipBody", "Near another enemy: FLING.  Near a hazard: THROW.  Alone: SHIELD."), 6.f);
				UE_LOG(LogAnanse, Log, TEXT("Twist tutorial card shown"));
				break;
			}
		}
	}
	if (SubtitleTimeLeft > 0.f)
	{
		SubtitleTimeLeft -= DeltaSeconds;
		if (SubtitleTimeLeft <= 0.f)
		{
			SubtitleLine = FText::GetEmpty();
			SubtitleSpeaker = FText::GetEmpty();
		}
	}
	if (CardTimeLeft > 0.f)
	{
		CardTimeLeft -= DeltaSeconds;
		if (CardTimeLeft <= 0.f)
		{
			CardTitle = FText::GetEmpty();
			CardBody = FText::GetEmpty();
		}
	}
	if (PromptTimeLeft > 0.f)
	{
		PromptTimeLeft -= DeltaSeconds;
		if (PromptTimeLeft <= 0.f)
		{
			PromptText = FText::GetEmpty();
		}
	}
}

static TAutoConsoleVariable<int32> CVarAnanseLogKeys(TEXT("Ananse.LogKeys"), 0, TEXT("1 = log every raw key event the player controller receives"));

bool AAnansePlayerController::InputKey(const FInputKeyEventArgs& Params)
{
	if (Params.Event == IE_Pressed || (Params.Key.IsAxis1D() && FMath::Abs(Params.AmountDepressed) > 0.5f))
	{
		bLastInputGamepad = Params.Key.IsGamepadKey();
	}
#if !UE_BUILD_SHIPPING
	if (CVarAnanseLogKeys.GetValueOnGameThread() > 0 && Params.Event != IE_Axis)
	{
		UE_LOG(LogAnanse, Display, TEXT("RAWKEY %s %s"), *Params.Key.ToString(), Params.Event == IE_Pressed ? TEXT("pressed") : (Params.Event == IE_Released ? TEXT("released") : TEXT("other")));
	}
#endif
	return Super::InputKey(Params);
}

bool AAnansePlayerController::ShouldUseTouchControls() const
{
	// are we on a mobile platform? Should we force touch?
	return SVirtualJoystick::ShouldDisplayTouchInterface() || bForceTouchControls;
}
