// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseHungryGhost.h"
#include "AnanseOwuoHerald.generated.h"

class AAnanseStoryFigure;

/**
 *  Owuo's herald, the Prologue boss: a short fight Ananse cannot win (the PRD's scripted loss).
 *  Blows land but barely mark him and his Composure snaps back. After about a minute (sooner if
 *  Ananse lands enough hits or is close to falling) Death's messenger ends it: Ananse is thrown
 *  down, and the herald rises into the sky with Ntikuma. Never lets Ananse die (his blows stop
 *  short of the last of Ananse's Health), so the fight can't be lost the wrong way or got stuck in.
 */
UCLASS()
class ANANSE_API AAnanseOwuoHerald : public AAnanseHungryGhost
{
	GENERATED_BODY()

public:

	AAnanseOwuoHerald();

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald")
	float MaxHealthValue = 500.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald")
	float MaxComposureValue = 300.f;

	/** The fight always ends this long after it starts */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald", meta=(Units="s"))
	float FightLength = 75.f;

	/** ...or this early, once Ananse has landed HitsToEnd blows */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald", meta=(Units="s"))
	float MinFightTime = 45.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald")
	int32 HitsToEnd = 18;

	/** ...or straight away when Ananse is down to this much Health */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald")
	float EndAtPlayerHealth = 30.f;

	/** Share of Health damage he ignores */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Herald", meta=(ClampMin="0", ClampMax="1"))
	float DamageResist = 0.85f;

	UFUNCTION(BlueprintPure, Category="Herald")
	bool IsFightStarted() const { return bStarted; }

	UFUNCTION(BlueprintPure, Category="Herald")
	bool HasTakenNtikuma() const { return bTookNtikuma; }

	/** End the fight now (scripted tests) */
	void ForceEndForTest() { TakeNtikuma(TEXT("test")); }

	float GetFightTime() const { return FightTime; }
	int32 GetHitsTaken() const { return HitsTaken; }

	virtual bool PerformAttack() override;
	virtual bool CanBeKilledByDamage() const override { return false; }
	virtual FText GetNotTwistableHint() const override;

protected:

	virtual void BeginPlay() override;
	virtual void OnHealthLost(float Amount) override;
	virtual void OnComposureLost(float Amount) override;
	virtual void ResetEnemy() override;
	virtual int32 GetAttackClip() const override;

	UFUNCTION()
	void HandleHeraldBroken(AAnanseEnemyBase* Enemy, bool bBroken);

private:

	void ApplyStats();
	void Speak(const FText& Line, float Duration = 4.f);
	void TakeNtikuma(const TCHAR* Why);
	void FightTick();

	FTimerHandle FightTimer;

	UPROPERTY(Transient)
	TObjectPtr<AAnanseStoryFigure> Ntikuma;

	/** Owuo himself, who appears as his herald takes the boy (hidden until then) */
	UPROPERTY(Transient)
	TObjectPtr<AAnanseStoryFigure> OwuoFigure;

	bool bStarted = false;
	bool bEnding = false;
	bool bTookNtikuma = false;
	bool bSaidMid = false;
	float FightTime = 0.f;
	int32 HitsTaken = 0;
	int32 AttackCount = 0;
	bool bCall = false;
	float RiseTime = -1.f;
	FVector RiseFrom = FVector::ZeroVector;
	FVector NtikumaFrom = FVector::ZeroVector;
};
