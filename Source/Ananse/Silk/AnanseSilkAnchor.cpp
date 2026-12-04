// Legend of Ananse

#include "AnanseSilkAnchor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAnanseSilkAnchor::AAnanseSilkAnchor()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Placeholder: a glowing-ish knot of silk
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetStaticMesh(SphereMesh.Object);
	Mesh->SetRelativeScale3D(FVector(0.5f));
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	LandingPoint = CreateDefaultSubobject<USceneComponent>(TEXT("LandingPoint"));
	LandingPoint->SetupAttachment(Root);
	LandingPoint->SetRelativeLocation(FVector(0.f, 0.f, -400.f));
}

void AAnanseSilkAnchor::SetLandingOffset(const FVector& Offset)
{
	LandingPoint->SetRelativeLocation(Offset);
}

FVector AAnanseSilkAnchor::GetLandingLocation() const
{
	return LandingPoint->GetComponentLocation();
}

FVector AAnanseSilkAnchor::GetLockOnLocation_Implementation() const
{
	return Mesh->GetComponentLocation();
}
