// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseWaveSpawner.generated.h"

class UBoxComponent;
class AAnanseEnemyBase;
class AAnanseGate;

USTRUCT(BlueprintType)
struct ANANSE_API FAnanseWave
{
	GENERATED_BODY()

	/** Spawn points relative to the spawner */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Wave", meta=(MakeEditWidget))
	TArray<FVector> SpawnPoints;
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_OneParam(FAnanseWavesEvent, class AAnanseWaveSpawner*, Spawner);

/**
 *  Gauntlet encounter: when Ananse walks in, spawns wave after wave of enemies (each wave
 *  once the previous is defeated) and opens LinkedGate when all are cleared.
 */
UCLASS()
class ANANSE_API AAnanseWaveSpawner : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Trigger;

public:

	AAnanseWaveSpawner();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves")
	TSubclassOf<AAnanseEnemyBase> EnemyClass;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves")
	TArray<FAnanseWave> Waves;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Waves")
	TObjectPtr<AAnanseGate> LinkedGate;

	UPROPERTY(BlueprintAssignable, Category="Waves")
	FAnanseWavesEvent OnCleared;

	UFUNCTION(BlueprintCallable, Category="Waves")
	void StartEncounter();

	UFUNCTION(BlueprintCallable, Category="Waves")
	void SetExtent(const FVector& HalfExtent);

	/** Add a wave from Python/Blueprint (relative spawn points) */
	UFUNCTION(BlueprintCallable, Category="Waves")
	void AddWave(const TArray<FVector>& SpawnPoints);

	UFUNCTION(BlueprintPure, Category="Waves")
	int32 GetCurrentWave() const { return CurrentWave; }

	UFUNCTION(BlueprintPure, Category="Waves")
	bool IsCleared() const { return bCleared; }

	const TArray<TWeakObjectPtr<AAnanseEnemyBase>>& GetAliveEnemies() const { return Spawned; }

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:

	void SpawnWave(int32 Index);
	void CheckWave();

	TArray<TWeakObjectPtr<AAnanseEnemyBase>> Spawned;
	int32 CurrentWave = -1;
	bool bCleared = false;
	FTimerHandle CheckTimer;
};
