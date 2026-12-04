// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseEnemyBase.h"
#include "AnanseHungryGhost.generated.h"

class UStaticMeshComponent;
class UMaterialInstanceDynamic;

UENUM(BlueprintType)
enum class EAnanseGhostState : uint8
{
	Patrol,
	/** Just spotted Ananse: a short pause before giving chase */
	Noticed,
	Chase,
	Attack,
	/** Catching its breath after a swipe */
	Recover,
	/** Pinned, staggered, held, thrown or Composure broken */
	Stunned
};

/**
 *  The Prologue's warm-up enemy: a hungry ghost that drifts on patrol, notices Ananse,
 *  closes in and swipes with a telegraphed claw. Driven by AAnanseGhostAIController.
 *  Never walks off a ledge on its own (only silk yanks and Twists can send it over).
 *  Placeholder look from engine shapes: pale body, head, trailing wisp and a claw.
 */
UCLASS()
class ANANSE_API AAnanseHungryGhost : public AAnanseEnemyBase
{
	GENERATED_BODY()

protected:

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> BodyMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> HeadMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> WispMesh;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<USceneComponent> ClawPivot;

	UPROPERTY(VisibleAnywhere, Category="Components")
	TObjectPtr<UStaticMeshComponent> ClawMesh;

	/** Recolour the body parts now (state changes) */
	void RefreshColor();

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

public:

	AAnanseHungryGhost();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Senses", meta=(Units="cm"))
	float SightRange = 1500.f;

	/** Gives up the chase beyond this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Senses", meta=(Units="cm"))
	float LoseInterestRange = 2500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Senses", meta=(Units="s"))
	float NoticeTime = 0.5f;

	/** Starts a swipe when this close */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Combat", meta=(Units="cm"))
	float AttackStartRange = 190.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Combat", meta=(Units="s"))
	float RecoverTime = 1.0f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Movement", meta=(Units="cm/s"))
	float PatrolSpeed = 140.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Movement", meta=(Units="cm/s"))
	float ChaseSpeed = 330.f;

	/** Patrol points relative to the start spot */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Movement", meta=(MakeEditWidget))
	TArray<FVector> PatrolOffsets = { FVector(300.f, 0.f, 0.f), FVector(0.f, 300.f, 0.f), FVector(-300.f, 0.f, 0.f), FVector(0.f, -300.f, 0.f) };

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Look")
	FLinearColor PaleColor = FLinearColor(0.78f, 0.86f, 0.95f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Look")
	FLinearColor TelegraphColor = FLinearColor(0.75f, 0.1f, 0.35f);

	UFUNCTION(BlueprintPure, Category="Ghost")
	EAnanseGhostState GetGhostState() const { return GhostState; }

	void SetGhostState(EAnanseGhostState NewState);

	/** Has noticed Ananse and not lost interest */
	bool bAware = false;

	FVector GetHomeLocation() const { return HomeLocation; }

protected:

	virtual void BeginPlay() override;
	virtual void OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase) override;
	virtual void OnPinnedChanged(bool bPinned) override;
	virtual void OnHitFlashChanged() override { RefreshColor(); }
	virtual void ResetEnemy() override;

	UFUNCTION()
	void HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bBroken);

private:

	EAnanseGhostState GhostState = EAnanseGhostState::Patrol;
	FVector HomeLocation = FVector::ZeroVector;
};
