// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseEnemyBase.h"
#include "AnanseTrainingDummy.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

/**
 *  A target that just stands there, for testing lock-on, the staff and Composure.
 *  Placeholder body built from engine basic shapes. Colour shows its state:
 *  wood = normal, blue = pinned, gold = Composure broken (open to Twist).
 *  Composure refills a few seconds after breaking so it can be tested again.
 */
UCLASS()
class ANANSE_API AAnanseTrainingDummy : public AAnanseEnemyBase
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

public:

	AAnanseTrainingDummy();

	/** Seconds after Composure breaks before it refills. 0 = never */
	UPROPERTY(EditAnywhere, Category="Training Dummy", meta=(ClampMin="0", Units="s"))
	float ComposureResetDelay = 4.f;

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor NormalColor = FLinearColor(0.45f, 0.28f, 0.12f);

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor PinnedColor = FLinearColor(0.1f, 0.35f, 0.9f);

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor BrokenColor = FLinearColor(1.f, 0.75f, 0.05f);

protected:

	virtual void BeginPlay() override;
	virtual void OnPinnedChanged(bool bPinned) override;

	UFUNCTION()
	void HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bBroken);

private:

	void RefreshColor();
	void ResetComposure();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	bool bPinned = false;
	bool bBroken = false;
	FTimerHandle ResetTimer;
};
