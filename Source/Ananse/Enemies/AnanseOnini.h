// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseHungryGhost.h"
#include "AnanseOnini.generated.h"

class AAnansePalmBranch;
class UAnimSequence;
class USplineMeshComponent;
class UStaticMeshComponent;

UENUM(BlueprintType)
enum class EAnanseOniniPhase : uint8
{
	/** Learn his lunges and coils: blows barely hurt him, his Composure won't break */
	Patterns,
	/** He is angry and careless: tricks drain his Composure */
	Composure,
	/** Reeling: Silk Bind him to the palm branch (or taunt him with it first) to win */
	Trick,
	Defeated
};

/**
 *  Onini the python, Act I boss. Phase 1: survive his lunge and coil (slip them); damage does
 *  little. Phase 2: break his Composure with tricks. Phase 3 replays the folk trick: taunt him
 *  with the fallen palm branch (pin the staff in its tip, or Silk Pull it while locked on), he
 *  stretches along it to prove he is longer - bind him to it to win.
 */
UCLASS()
class ANANSE_API AAnanseOnini : public AAnanseHungryGhost
{
	GENERATED_BODY()

public:

	AAnanseOnini();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini")
	float MaxHealthValue = 600.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini")
	float MaxComposureValue = 450.f;

	/** Attacks Ananse must avoid before phase 2 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini")
	int32 AvoidsToEndPhase1 = 6;

	/** Share of Health damage ignored in phase 1 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini", meta=(ClampMin="0", ClampMax="1"))
	float Phase1DamageResist = 0.85f;

	/** How long he lies stretched along the branch */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini", meta=(Units="s"))
	float StretchTime = 7.f;

	/** While reeling, he thrashes this often (a wide coil to slip) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini", meta=(Units="s"))
	float ThrashEvery = 4.5f;

	/** Left reeling this long without being bound or taunted, he calms back into phase 2 */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini", meta=(Units="s"))
	float CalmAfter = 25.f;

	/** Share of his Composure he has back when he calms down */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini", meta=(ClampMin="0", ClampMax="1"))
	float CalmComposure = 0.5f;

	/** The palm branch of the trick (found nearby if not set) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Onini")
	TObjectPtr<AAnansePalmBranch> PalmBranch;

	UFUNCTION(BlueprintPure, Category="Onini")
	EAnanseOniniPhase GetPhase() const { return Phase; }

	UFUNCTION(BlueprintPure, Category="Onini")
	bool IsStretched() const { return bStretched; }

	int32 GetAvoidedAttacks() const { return Avoided; }
	int32 GetThrashCount() const { return Thrashes; }
	int32 GetCalmCount() const { return Calms; }

	virtual bool CanAttack() const override;

	/** Jump straight to a phase (debug / tests) */
	void ForcePhase(EAnanseOniniPhase NewPhase);

	virtual bool PerformAttack() override;
	virtual AActor* GetBindPartnerOverride() const override;
	virtual void OnSilkBound(AActor* Partner, AActor* Binder) override;
	virtual void Tick(float DeltaSeconds) override;

protected:

	virtual void BeginPlay() override;
	virtual void OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase) override;
	virtual void OnHealthLost(float Amount) override;
	virtual void OnComposureLost(float Amount) override;
	virtual bool CanRecoverComposure() const override { return Phase < EAnanseOniniPhase::Trick; }

public:
	/** Only the palm-branch trick beats Onini: damage leaves him at 1 Health */
	virtual bool CanBeKilledByDamage() const override { return Phase == EAnanseOniniPhase::Defeated; }
	virtual FText GetNotTwistableHint() const override;
protected:

	UFUNCTION()
	void HandleProvoked(AAnansePalmBranch* Branch);

	UFUNCTION()
	void HandleOniniBroken(AAnanseEnemyBase* Enemy, bool bBroken);

private:

	void EnterPhase(EAnanseOniniPhase NewPhase);
	void Say(const FString& Title, const FString& Body, float Duration);

	UPROPERTY(VisibleAnywhere, Category="Components")
	TArray<TObjectPtr<UStaticMeshComponent>> Segments;

	/** The art body (SKM_Onini) and its clips: Idle, Lunge, Bite, Rear, Hit */
	bool bArtBody = false;
	UPROPERTY(Transient)
	TMap<FName, TObjectPtr<UAnimSequence>> Clips;
	FName CurrentClip;
	/** What follows a one-shot clip (Idle unless set, e.g. Stretch -> StretchHold) */
	FName NextClip;
	float ClipLeft = 0.f;
	void PlayClip(FName Clip, bool bLoop);

	/** Lying along the palm branch: SM_Onini_BodySegment tiled on spline meshes */
	UPROPERTY(Transient)
	TArray<TObjectPtr<USplineMeshComponent>> BranchBody;
	void ShowBranchBody(bool bShow);

	/** The silk that ties him to the branch: two bands at 1/3 and 2/3 of its length, cinching tight */
	UPROPERTY(Transient)
	TArray<TObjectPtr<UStaticMeshComponent>> SilkBands;
	float BandAlpha = -1.f;
	void TieSilkBands();

	EAnanseOniniPhase Phase = EAnanseOniniPhase::Patterns;
	int32 Avoided = 0;
	int32 AttackCount = 0;
	bool bStretched = false;
	bool bThrashing = false;
	float TrickTime = 0.f;
	float ThrashLeft = 0.f;
	int32 Thrashes = 0;
	int32 Calms = 0;
	/** Bound towards the branch before he stretched: tie him as soon as he lies along it */
	bool bTieOnArrival = false;
	float StretchLeft = 0.f;
	float MoveAlpha = -1.f;
	FVector MoveFrom = FVector::ZeroVector;
	FVector MoveTo = FVector::ZeroVector;
	FRotator MoveRot = FRotator::ZeroRotator;
};
