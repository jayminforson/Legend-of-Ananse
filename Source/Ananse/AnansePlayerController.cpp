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
