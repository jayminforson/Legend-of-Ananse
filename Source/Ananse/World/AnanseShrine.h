// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Actor.h"
#include "AnanseShrine.generated.h"

class UBoxComponent;
class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/** Ancestor shrine: walking into it makes it the checkpoint Ananse returns to after death */
UCLASS()
class ANANSE_API AAnanseShrine : public AActor
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> Root;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UBoxComponent> Trigger;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BaseMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> FlameMesh;

	/** Where Ananse reappears (move it in the level) */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> RespawnPoint;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<class UPointLightComponent> Glow;

public:

	AAnanseShrine();

	UFUNCTION(BlueprintPure, Category="Shrine")
	bool IsActiveCheckpoint() const;

	/** Shown when lit */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Shrine")
	FText LitPrompt = NSLOCTEXT("Ananse", "ShrineLit", "Shrine lit - your spirit will return here");

	void Activate(class AAnanseCharacter* Ananse);

	/** Half size of the area that lights the shrine (make it span the path so nobody walks past) */
	UFUNCTION(BlueprintCallable, Category="Shrine")
	void SetTriggerExtent(const FVector& HalfExtent);

protected:

	virtual void BeginPlay() override;

	UFUNCTION()
	void HandleOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult);

private:

	UPROPERTY(Transient)
	TObjectPtr<UMaterialInstanceDynamic> FlameMaterial;
};
