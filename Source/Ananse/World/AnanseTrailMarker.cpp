// Legend of Ananse

#include "AnanseTrailMarker.h"
#include "AnanseArt.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAnanseTrailMarker::AAnanseTrailMarker()
{
	PrimaryActorTick.bCanEverTick = true;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	Orb = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Orb"));
	RootComponent = Orb;
	Orb->SetStaticMesh(SphereMesh.Object);
	Orb->SetRelativeScale3D(FVector(0.22f));
	Orb->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Orb->SetCastShadow(false);
	Light = CreateDefaultSubobject<UPointLightComponent>(TEXT("Light"));
	Light->SetupAttachment(Orb);
	Light->SetIntensity(2500.f);
	Light->SetAttenuationRadius(450.f);
	Light->SetCastShadows(false);
}

void AAnanseTrailMarker::BeginPlay()
{
	Super::BeginPlay();
	Base = GetActorLocation();
	Phase = FMath::FRandRange(0.f, 6.28f);
	Light->SetLightColor(Color);
	if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Orb))
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}

void AAnanseTrailMarker::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Phase += DeltaSeconds * 2.f;
	SetActorLocation(Base + FVector(0.f, 0.f, FMath::Sin(Phase) * 12.f));
}
