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
	Stunned,
	/** Heard something: going to look */
	Investigate,
	/** Lost sight of Ananse: searching where it last saw him */
	Search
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
	float SightRange = 1100.f;

	/** Gives up the chase beyond this */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Senses", meta=(Units="cm"))
	float LoseInterestRange = 1800.f;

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
	FLinearColor PaleColor = FLinearColor(0.62f, 0.82f, 1.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Look")
	FLinearColor TelegraphColor = FLinearColor(0.75f, 0.1f, 0.35f);

	/** Blender-made body (skinned to SK_Mannequin); empty or missing = engine-shape placeholder */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Look")
	FSoftObjectPath ArtMesh;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Look")
	float ArtMeshScale = 1.f;

	/** Rim colour on the art body while calm (state colours - broken, pinned, telegraph - replace it) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Look")
	FLinearColor ArtRimColor = FLinearColor(0.62f, 0.82f, 1.f);

	UFUNCTION(BlueprintPure, Category="Ghost|Look")
	bool IsUsingArtMesh() const { return bUsingArtMesh; }

	UFUNCTION(BlueprintPure, Category="Ghost")
	EAnanseGhostState GetGhostState() const { return GhostState; }

	void SetGhostState(EAnanseGhostState NewState);

	/** Has noticed Ananse and not lost interest */
	bool bAware = false;

	/** Half-angle of its sight (degrees); closer than ProximitySense it notices Ananse whatever the angle */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Senses")
	float SightHalfAngle = 65.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Ghost|Senses", meta=(Units="cm"))
	float ProximitySense = 300.f;

	/** Where it last saw Ananse (world) */
	FVector LastKnownPlayerLocation = FVector::ZeroVector;

	/** React to a blow from Attacker's side: a directional flinch, a stagger on heavy blows */
	void PlayHitReaction(const FVector& FromLocation, float Amount);

	FVector GetHomeLocation() const { return HomeLocation; }

protected:

	virtual void BeginPlay() override;
	virtual void OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase) override;
	virtual void OnPinnedChanged(bool bPinned) override;
	virtual void OnHitFlashChanged() override { RefreshColor(); }
	virtual void ResetEnemy() override;
	virtual void OnStruck(float Amount) override;

	UFUNCTION()
	void HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bBroken);

	/** The art body is on: attach hand props etc. */
	virtual void OnArtMeshApplied();

	/** Which Manny attack clip the next swing plays (0..2 = attack 1..3, 3 = charged) */
	virtual int32 GetAttackClip() const;

	/** Static mesh prop in a hand socket of the art body (nullptr if the prop is missing) */
	UStaticMeshComponent* AttachHandProp(const TCHAR* PropName, FName Socket, const FVector& Offset, const FRotator& Rotation);

	bool bUsingArtMesh = false;
	bool bSagging = false;
	int32 SwingCount = 0;

private:

	EAnanseGhostState GhostState = EAnanseGhostState::Patrol;
	FVector HomeLocation = FVector::ZeroVector;
};
