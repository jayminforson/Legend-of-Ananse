// Legend of Ananse

#include "AnanseColorShape.h"
#include "Components/StaticMeshComponent.h"
#include "Materials/MaterialInstanceDynamic.h"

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
	if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
