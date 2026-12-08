// Legend of Ananse

#include "AnanseWaveSpawner.h"
#include "AnanseCharacter.h"
#include "AnanseEnemyBase.h"
#include "AnanseGate.h"
#include "AnanseHungryGhost.h"
#include "AnanseGraveKeeper.h"
#include "AnanseSettings.h"
#include "Ananse.h"
#include "Components/BoxComponent.h"
#include "Engine/World.h"
#include "TimerManager.h"

AAnanseWaveSpawner::AAnanseWaveSpawner()
{
	Trigger = CreateDefaultSubobject<UBoxComponent>(TEXT("Trigger"));
	RootComponent = Trigger;
	Trigger->SetBoxExtent(FVector(300.f, 800.f, 300.f));
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->ShapeColor = FColor::Orange;
	EnemyClass = AAnanseHungryGhost::StaticClass();
}

void AAnanseWaveSpawner::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AAnanseWaveSpawner::HandleOverlap);
}

void AAnanseWaveSpawner::SetExtent(const FVector& HalfExtent)
{
	Trigger->SetBoxExtent(HalfExtent);
}

void AAnanseWaveSpawner::AddWave(const TArray<FVector>& SpawnPoints)
{
	FAnanseWave& Wave = Waves.AddDefaulted_GetRef();
	Wave.SpawnPoints = SpawnPoints;
}

void AAnanseWaveSpawner::HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	if (Cast<AAnanseCharacter>(OtherActor))
	{
		StartEncounter();
	}
}

void AAnanseWaveSpawner::StartEncounter()
{
	if (CurrentWave >= 0 || bCleared || Waves.Num() == 0)
	{
		return;
	}
	// Difficulty: Story and Easy lose the last wave
	const EAnanseDifficulty Difficulty = AnanseSettings::Get().Difficulty;
	if ((Difficulty == EAnanseDifficulty::Story || Difficulty == EAnanseDifficulty::Easy) && Waves.Num() > 1)
	{
		Waves.SetNum(Waves.Num() - 1);
		UE_LOG(LogAnanse, Log, TEXT("%s: %s - one wave fewer"), *GetName(), *AnanseSettings::DifficultyName(Difficulty).ToString());
	}
	SpawnWave(0);
	GetWorldTimerManager().SetTimer(CheckTimer, this, &AAnanseWaveSpawner::CheckWave, 0.5f, true);
}

void AAnanseWaveSpawner::SpawnWave(int32 Index)
{
	CurrentWave = Index;
	Spawned.Reset();
	FActorSpawnParameters Params;
	Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
	for (const FVector& Point : Waves[Index].SpawnPoints)
	{
		const FVector Location = GetActorTransform().TransformPosition(Point);
		if (AAnanseEnemyBase* Enemy = GetWorld()->SpawnActor<AAnanseEnemyBase>(EnemyClass, Location, GetActorRotation(), Params))
		{
			if (AAnanseHungryGhost* Ghost = Cast<AAnanseHungryGhost>(Enemy))
			{
				Ghost->bAware = true; // wave enemies come straight for Ananse
			}
			Spawned.Add(Enemy);
		}
	}
	// Hard: an elite joins the last wave
	if (AnanseSettings::Get().Difficulty == EAnanseDifficulty::Hard && Index == Waves.Num() - 1 && Waves[Index].SpawnPoints.Num() > 0)
	{
		const FVector Location = GetActorTransform().TransformPosition(Waves[Index].SpawnPoints[0] + FVector(250.f, 0.f, 60.f));
		if (AAnanseGraveKeeper* Elite = GetWorld()->SpawnActor<AAnanseGraveKeeper>(AAnanseGraveKeeper::StaticClass(), Location, GetActorRotation(), Params))
		{
			Elite->bAware = true;
			Spawned.Add(Elite);
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("%s: wave %d of %d (%d enemies)"), *GetName(), Index + 1, Waves.Num(), Spawned.Num());
}

void AAnanseWaveSpawner::CheckWave()
{
	for (const TWeakObjectPtr<AAnanseEnemyBase>& Enemy : Spawned)
	{
		if (Enemy.IsValid() && !Enemy->IsDefeated())
		{
			return;
		}
	}
	if (CurrentWave + 1 < Waves.Num())
	{
		SpawnWave(CurrentWave + 1);
		return;
	}
	bCleared = true;
	GetWorldTimerManager().ClearTimer(CheckTimer);
	UE_LOG(LogAnanse, Log, TEXT("%s: all waves cleared"), *GetName());
	if (LinkedGate)
	{
		LinkedGate->Open();
	}
	OnCleared.Broadcast(this);
}
