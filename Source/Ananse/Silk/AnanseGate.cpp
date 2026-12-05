// Legend of Ananse

#include "AnanseGate.h"
#include "AnanseArt.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "AnanseEnemyBase.h"
#include "TimerManager.h"

AAnanseGate::AAnanseGate()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	// Placeholder: a 4 m wide, 4 m tall, 30 cm thick slab, origin at its base
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
	Mesh->SetStaticMesh(CubeMesh.Object);
	Mesh->SetRelativeScale3D(FVector(0.3f, 4.f, 4.f));
	Mesh->SetMobility(EComponentMobility::Movable);
	Mesh->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}

void AAnanseGate::BeginPlay()
{
	Super::BeginPlay();
	ClosedLocation = GetActorLocation();
	if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Mesh))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.6f, 0.06f, 0.04f)); // gates are red
	}
	if (OpenWhenDefeated.Num() > 0)
	{
		GetWorldTimerManager().SetTimer(EncounterTimer, this, &AAnanseGate::CheckEncounter, 0.5f, true);
	}
}

void AAnanseGate::CheckEncounter()
{
	for (const TObjectPtr<AAnanseEnemyBase>& Enemy : OpenWhenDefeated)
	{
		if (Enemy && !Enemy->IsDefeated())
		{
			return;
		}
	}
	GetWorldTimerManager().ClearTimer(EncounterTimer);
	Open();
}

void AAnanseGate::Open()
{
	if (bOpen)
	{
		return;
	}
	bOpen = true;
	Alpha = 0.f;
	SetActorTickEnabled(true);
	OnOpened.Broadcast(this);
}

void AAnanseGate::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	Alpha = FMath::Min(Alpha + DeltaSeconds / OpenTime, 1.f);
	SetActorLocation(ClosedLocation + OpenOffset * FMath::InterpEaseInOut(0.f, 1.f, Alpha, 2.f));
	if (Alpha >= 1.f)
	{
		SetActorTickEnabled(false);
	}
}
