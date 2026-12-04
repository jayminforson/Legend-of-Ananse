// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnanseGameMode.h"

#include "AnansePlayerCharacter.h"
#include "AnansePlayerController.h"

AAnanseGameMode::AAnanseGameMode()
{
	// Pure C++ defaults so maps work without the (gitignored) template Blueprints
	DefaultPawnClass = AAnansePlayerCharacter::StaticClass();
	PlayerControllerClass = AAnansePlayerController::StaticClass();
}
