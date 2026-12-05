// Legend of Ananse

#include "AnanseSilkLever.h"
#include "AnanseArt.h"
#include "AnanseGate.h"
#include "Ananse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "Materials/MaterialInstanceDynamic.h"

AAnanseSilkLever::AAnanseSilkLever()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	BaseMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BaseMesh"));
	BaseMesh->SetupAttachment(Root);
	BaseMesh->SetStaticMesh(CubeMesh.Object);
	BaseMesh->SetRelativeLocation(FVector(0.f, 0.f, 25.f));
	BaseMesh->SetRelativeScale3D(FVector(0.6f, 0.6f, 0.5f));

	// Handle leans back (towards -X) until pulled forward
	HandlePivot = CreateDefaultSubobject<USceneComponent>(TEXT("HandlePivot"));
	HandlePivot->SetupAttachment(Root);
	HandlePivot->SetRelativeLocation(FVector(0.f, 0.f, 50.f));
	HandlePivot->SetRelativeRotation(FRotator(0.f, 0.f, 0.f));

	HandleMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HandleMesh"));
	HandleMesh->SetupAttachment(HandlePivot);
	HandleMesh->SetStaticMesh(CylinderMesh.Object);
	HandleMesh->SetRelativeLocation(FVector(0.f, 0.f, 60.f));
	HandleMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 1.2f));
	HandleMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	HandlePivot->SetRelativeRotation(FRotator(-35.f, 0.f, 0.f));
}

void AAnanseSilkLever::BeginPlay()
{
	Super::BeginPlay();
	for (UStaticMeshComponent* M : { BaseMesh.Get(), HandleMesh.Get() })
	{
		if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(M))
		{
			MID->SetVectorParameterValue(TEXT("Color"), M == HandleMesh ? FLinearColor(1.f, 0.85f, 0.05f) : FLinearColor(0.45f, 0.35f, 0.05f)); // levers are yellow
		}
	}
}

FVector AAnanseSilkLever::GetLockOnLocation_Implementation() const
{
	return HandleMesh->GetComponentLocation() + HandleMesh->GetUpVector() * 50.f;
}

bool AAnanseSilkLever::Pull(AActor* PulledBy)
{
	if (bPulled)
	{
		return false;
	}
	bPulled = true;
	HandlePivot->SetRelativeRotation(FRotator(35.f, 0.f, 0.f));

	UE_LOG(LogAnanse, Log, TEXT("%s pulled by %s"), *GetName(), *GetNameSafe(PulledBy));
	OnPulled.Broadcast(this, PulledBy);

	if (LinkedGate)
	{
		LinkedGate->Open();
	}
	return true;
}
