// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseStoryFigure.generated.h"

class USkeletalMeshComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EAnanseFigureKind : uint8
{
	Ntikuma,
	OwuoHerald,
	OwuoHunter,
	OkonoreYaa,
	YaNsia,
	Owuo,
};

/**
 *  A non-fighting character standing in a scene (Ntikuma in the compound, Owuo's herald at the
 *  edge of the sky road). Uses the Blender-made body when present, else a coloured post.
 */
UCLASS()
class ANANSE_API AAnanseStoryFigure : public AActor
{
	GENERATED_BODY()

public:

	AAnanseStoryFigure();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Story Figure")
	EAnanseFigureKind Figure = EAnanseFigureKind::Ntikuma;

	/** Shown as the floating name label */
	UFUNCTION(BlueprintPure, Category="Story Figure")
	FText GetDisplayName() const;

	UFUNCTION(BlueprintPure, Category="Story Figure")
	bool IsUsingArtMesh() const { return bUsingArtMesh; }

protected:

	virtual void BeginPlay() override;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USkeletalMeshComponent> Body;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> Placeholder;

private:

	void AttachProp(const TCHAR* PropName, FName Socket);

	bool bUsingArtMesh = false;
};
