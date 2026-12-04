// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseEnemyBase.h"
#include "AnanseCombat.h"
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

	/** Seconds after Composure breaks before it refills. 0 = never */
	UPROPERTY(EditAnywhere, Category="Training Dummy", meta=(ClampMin="0", Units="s"))
	float ComposureResetDelay = 4.f;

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

	/** Wind-up before the hit window (arm raised, body red) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack", meta=(ClampMin="0.05", Units="s"))
	float TelegraphTime = 0.6f;

	/** How long the swing can connect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack", meta=(ClampMin="0.02", Units="s"))
	float HitWindowTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack", meta=(ClampMin="0", Units="cm"))
	float AttackReach = 260.f;

	/** Half-angle in front of the dummy the swing covers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack", meta=(ClampMin="0", ClampMax="180", Units="deg"))
	float AttackHalfAngle = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack", meta=(ClampMin="0"))
	float AttackDamage = 10.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Training Dummy|Attack")
	FAnansePerfectSlipSettings PerfectSlip;

	/** Start one swing now (telegraph, then hit window). Returns false if busy, pinned or defeated */
	UFUNCTION(BlueprintCallable, Category="Training Dummy|Attack")
	bool PerformAttack();

	UFUNCTION(BlueprintPure, Category="Training Dummy|Attack")
	bool IsAttacking() const { return AttackPhase != EPhase::Idle; }

	/** Outcome of the most recent swing */
	UFUNCTION(BlueprintPure, Category="Training Dummy|Attack")
	EAnanseAttackOutcome GetLastAttackOutcome() const { return LastOutcome; }

	/** Is a world point inside the swing? */
	bool IsInReach(const FVector& Point) const;

	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void OnPinnedChanged(bool bPinned) override;

	UFUNCTION()
	void HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bBroken);

private:

	void RefreshColor();
	void ResetComposure();
	void OpenHitWindow();
	void CloseHitWindow();
	void ScheduledAttack();

	enum class EPhase : uint8 { Idle, Telegraph, Window };
	EPhase AttackPhase = EPhase::Idle;
	EAnanseAttackOutcome LastOutcome = EAnanseAttackOutcome::Missed;
	bool bResolvedThisSwing = false;
	FTimerHandle AttackLoopTimer;
	FTimerHandle AttackPhaseTimer;

	UPROPERTY(Transient)
	TArray<TObjectPtr<UMaterialInstanceDynamic>> Materials;

	bool bPinned = false;
	bool bBroken = false;
	FTimerHandle ResetTimer;
};
