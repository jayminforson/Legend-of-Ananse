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
class ANANSE_API AAnanseGameMode : public AGameModeBase
{
	GENERATED_BODY()

public:
	
	/** Constructor */
	AAnanseGameMode();

	/** Make this the place Ananse returns to after death */
	void SetCheckpoint(AActor* Checkpoint, const FTransform& RespawnTransform);

	UFUNCTION(BlueprintPure, Category="Checkpoint")
	AActor* GetActiveCheckpoint() const { return ActiveCheckpoint.Get(); }

	/** Where Ananse respawns: the active checkpoint, else a player start */
	FTransform GetRespawnTransform(AController* Controller);

	/** Bring Ananse back at the checkpoint: full Health, enemies still alive back at their posts */
	UFUNCTION(BlueprintCallable, Category="Checkpoint")
	void RespawnAtCheckpoint(AController* Controller);

	/** Ananse died (Health 0 or fell): death card, then respawn */
	void HandleAnanseDeath(class AAnanseCharacter* Ananse, bool bFell);

	UFUNCTION(BlueprintPure, Category="Checkpoint")
	bool IsHandlingDeath() const { return bHandlingDeath; }

	/** Seconds the death card shows before respawning */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Checkpoint")
	float DeathCardTime = 2.5f;

	/** Composure costs and rules for this game. Empty = built-in defaults */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Tuning")
	TObjectPtr<UAnanseComposureTuning> ComposureTuning;

	virtual void InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage) override;
	virtual void StartPlay() override;

private:

	/** "Continue": the shrine (by name) to come back at, from the ?shrine= travel option */
	FString ContinueShrine;

	TWeakObjectPtr<AActor> ActiveCheckpoint;
	FTransform CheckpointTransform;
	bool bHasCheckpoint = false;
	bool bHandlingDeath = false;
	FTimerHandle DeathTimer;
};



