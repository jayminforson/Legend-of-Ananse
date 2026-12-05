// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseColorShape.generated.h"

class UStaticMeshComponent;
class UStaticMesh;

/** Grey-box helper: an engine shape with a flat colour (water, palm fronds, river banks) */
UCLASS()
class ANANSE_API AAnanseColorShape : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Mesh;

public:

	AAnanseColorShape();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shape")
	FLinearColor Color = FLinearColor::White;

	/** Set the mesh, colour and whether it blocks (from scripts) */
	UFUNCTION(BlueprintCallable, Category="Shape")
	void Setup(UStaticMesh* InMesh, FLinearColor InColor, bool bBlocks);

protected:

	virtual void BeginPlay() override;
};
