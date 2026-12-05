// Legend of Ananse

#include "AnanseColorShape.h"
#include "AnanseArt.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

AAnanseColorShape::AAnanseColorShape()
{
	Mesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("Mesh"));
	RootComponent = Mesh;
}

void AAnanseColorShape::Setup(UStaticMesh* InMesh, FLinearColor InColor, bool bBlocks)
{
	Mesh->SetStaticMesh(InMesh);
	Color = InColor;
	Mesh->SetCollisionProfileName(bBlocks ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
}

void AAnanseColorShape::BeginPlay()
{
	Super::BeginPlay();
	if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Mesh))
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
