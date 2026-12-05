// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseCharacter.h"
#include "AnansePlayerCharacter.generated.h"

class UStaticMeshComponent;
class USkeletalMesh;
class UAnimInstance;

/**
 *  Concrete, C++-only Ananse used by AAnanseGameMode.
 *  Needs no Blueprint: uses the mannequin mesh and animation if they exist in this copy of
 *  the project (they are Epic template content and not in git), otherwise shows a
 *  placeholder body made from engine shapes. Controls fall back to C++ defaults.
 */
UCLASS()
class ANANSE_API AAnansePlayerCharacter : public AAnanseCharacter
{
	GENERATED_BODY()

	/** Shown only when the mannequin mesh is not available */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> PlaceholderBody;

public:

	AAnansePlayerCharacter();

	/** Optional mesh, loaded only if present. Leave as is to use the template mannequin when available */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftObjectPtr<USkeletalMesh> OptionalMesh;

	/** Optional animation Blueprint for OptionalMesh */
	UPROPERTY(EditAnywhere, Category="Appearance")
	TSoftClassPtr<UAnimInstance> OptionalAnimClass;

	/** True when the placeholder body is being shown */
	UFUNCTION(BlueprintPure, Category="Appearance")
	bool IsUsingPlaceholderBody() const;

	/** True when the Blender-made Ananse mesh is in use */
	bool IsUsingArtMesh() const { return bUsingArtMesh; }

protected:

	virtual void PostInitializeComponents() override;

private:

	void ResolveAppearance();

	bool bUsingArtMesh = false;
};
