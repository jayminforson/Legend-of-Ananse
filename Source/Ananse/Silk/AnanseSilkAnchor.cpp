// Legend of Ananse

#include "AnanseSilkAnchor.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"
#include "Components/PointLightComponent.h"

AAnanseSilkAnchor::AAnanseSilkAnchor()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

	Root = CreateDefaultSubobject<USceneComponent>(TEXT("Root"));
	RootComponent = Root;

	// Placeholder: a glowing-ish knot of silk
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	Mesh->SetupAttachment(Root);
	Mesh->SetStaticMesh(SphereMesh.Object);
	Mesh->SetRelativeScale3D(FVector(0.8f));

	Glow = CreateDefaultSubobject<UPointLightComponent>(TEXT("Glow"));
	Glow->SetupAttachment(Root);
	Glow->SetIntensity(6000.f);
	Glow->SetAttenuationRadius(700.f);
	Glow->SetLightColor(FLinearColor(0.85f, 0.92f, 1.f));
	Glow->SetCastShadows(false);
	Mesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	LandingPoint = CreateDefaultSubobject<USceneComponent>(TEXT("LandingPoint"));
	LandingPoint->SetupAttachment(Root);
	LandingPoint->SetRelativeLocation(FVector(0.f, 0.f, -400.f));
}

void AAnanseSilkAnchor::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), bEnabled ? FLinearColor(1.f, 1.f, 1.f) : FLinearColor(0.5f, 0.45f, 0.35f));
	}
	Glow->SetVisibility(bEnabled);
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
