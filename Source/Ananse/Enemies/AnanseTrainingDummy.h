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

	/** Swinging arm for the optional attack */
	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> ArmPivot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ArmMesh;

public:

	AAnanseTrainingDummy();

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor NormalColor = FLinearColor(0.45f, 0.28f, 0.12f);

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor PinnedColor = FLinearColor(0.1f, 0.35f, 0.9f);

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor BrokenColor = FLinearColor(1.f, 0.75f, 0.05f);

	UPROPERTY(EditAnywhere, Category="Training Dummy")
	FLinearColor TelegraphColor = FLinearColor(0.9f, 0.08f, 0.05f);

	/** Swing at the player on a timer */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack")
	bool bAttacks = false;

	/** Seconds between swings */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack", meta=(ClampMin="0.5", Units="s"))
	float AttackInterval = 2.5f;

protected:

	virtual void BeginPlay() override;
	virtual void OnPinnedChanged(bool bPinned) override;
	virtual void OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase) override;
	virtual void OnHitFlashChanged() override { RefreshColor(); }

	UFUNCTION()
	void HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bBroken);

private:

	void RefreshColor();
	void ScheduledAttack();

	FTimerHandle AttackLoopTimer;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	bool bPinned = false;
	bool bBroken = false;
};
