// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/GameModeBase.h"
#include "AnanseComposureTuning.h"
#include "AnanseGameMode.generated.h"

/**
 *  Simple GameMode for a third person game
 */
UCLASS()
class AAnanseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	AAnanseGameMode();

	/** Composure costs and rules for this game. Empty = built-in defaults */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tuning")
	TObjectPtr<UAnanseComposureTuning> ComposureTuning;
};



