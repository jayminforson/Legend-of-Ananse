// Legend of Ananse

#include "AnansePalmBranch.h"
#include "Ananse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AAnansePalmBranch::AAnansePalmBranch()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	Trunk = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Trunk"));
	Trunk->SetupAttachment(RootComponent);
	Trunk->SetStaticMesh(CylinderMesh.Object);
	Trunk->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Trunk->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	Tip = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Tip"));
	Tip->SetupAttachment(RootComponent);
	Tip->SetStaticMesh(ConeMesh.Object);
	Tip->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	Tip->SetCollisionEnabled(ECollisionEnabled::NoCollision);
}

void AAnansePalmBranch::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	Trunk->SetRelativeLocation(FVector(Length * 0.5f, 0.f, 30.f));
	Trunk->SetRelativeScale3D(FVector(0.6f, 0.6f, Length / 100.f));
	Tip->SetRelativeLocation(FVector(Length + 60.f, 0.f, 30.f));
	Tip->SetRelativeScale3D(FVector(1.6f, 1.6f, 1.2f));
}

FVector AAnansePalmBranch::GetLockOnLocation_Implementation() const
{
	return GetEnd() + FVector(0.f, 0.f, 40.f);
}

void AAnansePalmBranch::Provoke(AActor* By)
{
	UE_LOG(LogAnanse, Log, TEXT("%s: Ananse taunts with the palm branch"), *GetName());
	OnProvoked.Broadcast(this);
}
