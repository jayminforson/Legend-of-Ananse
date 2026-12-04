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
#include "EnhancedInputComponent.h"
#include "InputAction.h"
#include "InputCoreTypes.h"
#include "Widgets/Input/SVirtualJoystick.h"

void AAnansePlayerController::BeginPlay()
{
	Super::BeginPlay();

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
		PauseMenu->Refresh();
		PauseMenu->AddToViewport(50);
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
		SetPause(false);
		SetInputMode(FInputModeGameOnly());
		SetShowMouseCursor(false);
	}
}

void AAnansePlayerController::ShowTextCard(const FText& Title, const FText& Body, float Duration)
{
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

void AAnansePlayerController::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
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
