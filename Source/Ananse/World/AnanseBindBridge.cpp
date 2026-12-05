// Legend of Ananse

#include "AnanseBindBridge.h"
#include "Ananse.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"

AAnanseBindBridge::AAnanseBindBridge()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	Hinge = CreateDefaultSubobject<USceneComponent>(TEXT("Hinge"));
	RootComponent = Hinge;
	Plank = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Plank"));
	Plank->SetupAttachment(Hinge);
	Plank->SetStaticMesh(CubeMesh.Object);
	Plank->SetMobility(EComponentMobility::Movable);
	Plank->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
}

void AAnanseBindBridge::OnConstruction(const FTransform& Transform)
{
	Super::OnConstruction(Transform);
	// Plank: Length long, 300 wide, 40 thick, hinged at its near end, top surface at the hinge height
	Plank->SetRelativeScale3D(FVector(Length / 100.f, 3.f, 0.4f));
	ApplyAngle(RaisedAngle);
}

void AAnanseBindBridge::ApplyAngle(float Angle)
{
	Hinge->SetRelativeRotation(FRotator(Angle, GetActorRotation().Yaw, 0.f));
	Hinge->SetUsingAbsoluteRotation(true);
	Plank->SetRelativeLocation(FVector(Length * 0.5f, 0.f, -20.f));
}

FVector AAnanseBindBridge::GetLockOnLocation_Implementation() const
{
	return Plank->GetComponentLocation() + Plank->GetForwardVector() * Length * 0.45f;
}

bool AAnanseBindBridge::OnSilkBound(AActor* Partner, AActor* Binder)
{
	if (bLowered)
	{
		return false;
	}
	bLowered = true;
	Alpha = 0.f;
	SetActorTickEnabled(true);
	UE_LOG(LogAnanse, Log, TEXT("%s tied to %s: lowering"), *GetName(), *GetNameSafe(Partner));
	return true;
}

void AAnanseBindBridge::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	Alpha = FMath::Min(1.f, Alpha + DeltaSeconds / 1.2f);
	ApplyAngle(FMath::Lerp(RaisedAngle, 0.f, FMath::InterpEaseIn(0.f, 1.f, Alpha, 2.f)));
	if (Alpha >= 1.f)
	{
		SetActorTickEnabled(false);
	}
}
