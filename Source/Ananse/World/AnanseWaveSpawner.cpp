// Legend of Ananse

#include "AnanseWaveSpawner.h"
#include "AnanseCharacter.h"
#include "AnanseEnemyBase.h"
#include "AnanseGate.h"
#include "AnanseHungryGhost.h"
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
