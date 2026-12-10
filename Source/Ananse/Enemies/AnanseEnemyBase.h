// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "AbilitySystemInterface.h"
#include "GameplayEffectTypes.h"
#include "AnanseLockOnTarget.h"
#include "AnanseCombat.h"
#include "AnanseEnemyBase.generated.h"

class UAbilitySystemComponent;
class UAnanseAttributeSet;
class AAnanseCharacter;

UENUM(BlueprintType)
enum class EAnanseEnemyAttackPhase : uint8
{
	Idle,
	/** Wind-up: readable warning before the hit */
	Telegraph,
	/** The swing can connect */
	Window
};

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FAnanseComposureBrokenChanged, AAnanseEnemyBase*, Enemy, bool, bBroken);

/**
 *  Base class for enemies Ananse can outwit.
 *  Owns its own Ability System Component and attribute set. When Composure falls to 0
 *  the enemy gains State.Composure.Broken, marking it open to a Twist; the tag is removed
 *  once Composure recovers above 0.
 */
UCLASS(abstract)
class ANANSE_API AAnanseEnemyBase : public ACharacter, public IAbilitySystemInterface, public IAnanseLockOnTarget
{
	GENERATED_BODY()

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta=(AllowPrivateAccess="true"))
	TObjectPtr<UAnanseAttributeSet> AttributeSet;

public:

	AAnanseEnemyBase();

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category="Abilities")
	UAnanseAttributeSet* GetAttributeSet() const { return AttributeSet; }

	/** Defeat this enemy: Health to 0, State.Dead, out of lock-on, collision off, hidden shortly after */
	UFUNCTION(BlueprintCallable, Category="Abilities")
	virtual void Defeat();

	UFUNCTION(BlueprintPure, Category="Abilities")
	bool IsDefeated() const { return bDefeated; }

	UPROPERTY(BlueprintAssignable, Category="Abilities")
	FAnanseComposureBrokenChanged OnDefeated;

	/** True while Composure is broken and the enemy is open to a Twist */
	UFUNCTION(BlueprintPure, Category="Abilities")
	bool IsOpenToTwist() const;

	//~ IAnanseLockOnTarget
	virtual FVector GetLockOnLocation_Implementation() const override;
	virtual bool CanBeLockedOn_Implementation() const override;

	/** Height above the actor origin the lock-on aims at (roughly chest height) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Lock-On", meta=(Units="cm"))
	float LockOnHeightOffset = 40.f;

	// --- Telegraphed attack (shared by all enemies; resolved by AnanseCombat so slips and shields work) ---

	/** Wind-up before the hit window */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attack", meta=(ClampMin="0.05", Units="s"))
	float TelegraphTime = 0.6f;

	/** How long the swing can connect */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attack", meta=(ClampMin="0.02", Units="s"))
	float HitWindowTime = 0.2f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attack", meta=(ClampMin="0", Units="cm"))
	float AttackReach = 260.f;

	/** Half-angle in front of the enemy the swing covers */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attack", meta=(ClampMin="0", ClampMax="180", Units="deg"))
	float AttackHalfAngle = 75.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attack", meta=(ClampMin="0"))
	float AttackDamage = 10.f;

	/** Big bodies (bosses): how much further back (cm) and higher Ananse's camera sits when he's close */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float CameraPullBack = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float CameraRaise = 0.f;

	/** Rough thickness of the body round its bones (cm): the camera keeps out of it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	float CameraBodyRadius = 0.f;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Attack")
	FAnansePerfectSlipSettings PerfectSlip;

	/** Start one swing at the player now (turns to face them). Returns false if it can't attack */
	UFUNCTION(BlueprintCallable, Category="Attack")
	virtual bool PerformAttack();

	/** Damage worth Share of Ananse's maximum Health (a boss's signature blow) */
	float ShareOfAnanseHealth(float Share) const;

	/** The current wind-up is a signature (heavy, unblockable-looking) attack: HUD marks it in red */
	bool bSignatureAttack = false;

	/** Not defeated, held, pinned, staggered or broken */
	UFUNCTION(BlueprintPure, Category="Attack")
	virtual bool CanAttack() const;

	UFUNCTION(BlueprintPure, Category="Attack")
	bool IsAttacking() const { return AttackPhase != EAnanseEnemyAttackPhase::Idle; }

	UFUNCTION(BlueprintPure, Category="Attack")
	EAnanseEnemyAttackPhase GetAttackPhase() const { return AttackPhase; }

	/** Outcome of the most recent swing */
	UFUNCTION(BlueprintPure, Category="Attack")
	EAnanseAttackOutcome GetLastAttackOutcome() const { return LastOutcome; }

	/** Is a world point inside the swing? */
	bool IsInReach(const FVector& Point) const;

	/** Stop a swing in progress (e.g. when pinned or broken) */
	void CancelAttack();

	/** Shown on the boss bar */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy")
	FText DisplayName;

	/** Gets a boss bar on the HUD while it is fighting */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy")
	bool bIsBoss = false;

	/** Can be Twisted when its Composure breaks (bosses may say no) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy")
	bool bTwistable = true;

	/** A silk bind on this enemy ties it to this partner instead of the usual choice (nullptr = usual) */
	virtual AActor* GetBindPartnerOverride() const { return nullptr; }

	/** This enemy was just tied by a silk bind */
	virtual void OnSilkBound(AActor* Partner, AActor* Binder) {}

	/** A Twist finishes this enemy (false for elites: they take TwistDamage instead) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy")
	bool bTwistDefeats = true;

	/** Health lost to a Twist when it doesn't defeat outright */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy")
	float TwistDamage = 100.f;

	/** How much hits shove this enemy (0 = never; big elites) */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Enemy")
	float KnockbackScale = 1.f;

	/** Feedback for being struck: brief white flash and a small shove away from From */
	void ReactToHit(const FVector& From, float Knockback);

	/** True for a moment after being struck (derived classes show it in their colours) */
	bool IsHitFlashing() const;

	/** Pinned, staggered or held */
	bool IsImmobilised() const;

	/** Bosses don't stay pinned or bound for long: after about 1.5 s they tear free, and for 5 s more nothing holds
	 *  them (so a boss can't be held down with bind after bind). Not during a scripted hold (CanRecoverComposure). */
	void UpdateBossBreakFree(float DeltaSeconds);

	/** In the air from a Twist throw or fling (lands -> false) */
	bool IsBeingThrown() const { return bBeingThrown; }

	/** Back to how it started: alive, full Health and Composure, at its start spot (debug / arena reset) */
	UFUNCTION(BlueprintCallable, Category="Abilities")
	virtual void ResetEnemy();

	virtual void Tick(float DeltaSeconds) override;
	virtual void Landed(const FHitResult& Hit) override;

	// --- Twist reactions (called by Ananse's Twist on a broken enemy) ---

	/** Thrown into another enemy: both lose heavy Composure on impact and the target staggers */
	void TwistFlingInto(AAnanseEnemyBase* Target, AActor* Instigator);

	/** Thrown towards a hazard point (e.g. over a pit) */
	void TwistThrowTowards(const FVector& Point, AActor* Instigator);

	/** Tied to Holder's front as a shield for Duration, absorbing one enemy attack */
	void TwistHoldAsShield(AAnanseCharacter* Holder, float Duration);

	/** Seconds left as Ananse's shield (0 when not held) */
	float GetShieldTimeLeft() const;
	float GetShieldDuration() const { return ShieldDuration; }

	/** Let go of a held shield. bAbsorbedHit = it took an attack for Ananse */
	void ReleaseFromShield(bool bAbsorbedHit);

	UFUNCTION(BlueprintPure, Category="Abilities")
	bool IsHeldAsShield() const { return HeldBy.IsValid(); }

	/** Fires when the enemy becomes open to a Twist, or recovers */
	UPROPERTY(BlueprintAssignable, Category="Abilities")
	FAnanseComposureBrokenChanged OnComposureBrokenChanged;

protected:

	virtual void BeginPlay() override;

	virtual void PossessedBy(AController* NewController) override;

	/** Called when State.Pinned is added or removed. Base version stops movement while pinned */
	virtual void OnPinnedChanged(bool bPinned);

	/** Blueprint hook for pinned reactions */
	UFUNCTION(BlueprintImplementableEvent, Category="Abilities", meta=(DisplayName="On Pinned Changed"))
	void BP_OnPinnedChanged(bool bPinned);

	/** Hooks for bosses: Health / Composure just went down by Amount (server) */
	virtual void OnHealthLost(float Amount) {}
	/** Any blow that cost Health (after OnHealthLost): hit reactions */
	virtual void OnStruck(float Amount) {}
	virtual void OnComposureLost(float Amount) {}

	/** False stops Composure regen and broken recovery (e.g. a boss's final phase) */
	virtual bool CanRecoverComposure() const { return true; }

public:
	/** Tuning log: light staff hits taken, and when the last attack began (TUNEKILL / TUNEATK lines) */
	int32 LightHitsTaken = 0;
	float BossHeldFor = 0.f;
	float BossFreeUntil = -1.f;
	float LastAttackStartTime = -1.f;

	/** False while Health damage must not finish this enemy (a boss that has to be beaten by a trick) */
	virtual bool CanBeKilledByDamage() const { return true; }

	/** Shown when Triangle is pressed at this enemy while it is broken but can't be Twisted */
	virtual FText GetNotTwistableHint() const { return FText::GetEmpty(); }
protected:

	/** Visual hook: the hit flash started or ended */
	virtual void OnHitFlashChanged() {}

	/** Visual hook for attack phases (arm raise, colour) */
	virtual void OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase) {}

	/** Blueprint hook for reactions (stagger animation, VFX) when Composure breaks or recovers */
	UFUNCTION(BlueprintImplementableEvent, Category="Abilities", meta=(DisplayName="On Composure Broken Changed"))
	void BP_OnComposureBrokenChanged(bool bBroken);

private:

	void InitAbilitySystem();

	void HandleComposureChanged(const FOnAttributeChangeData& Data);

	void HandlePinnedTagChanged(const FGameplayTag Tag, int32 NewCount);

	void HandleImmobileTagChanged(const FGameplayTag Tag, int32 NewCount);

	/** Stop movement while pinned, staggered or held; walk again otherwise */
	void UpdateMobility();

	/** Composure regen and broken recovery, from UAnanseComposureTuning */
	void TickComposureRecovery();

	void HandleFlingImpact();

	/** The Twist on this enemy has played out: defeat it (or hurt an elite badly) */
	void FinishTwist();

	bool bFinishTwistOnLanding = false;
	FTimerHandle TwistFinishTimer;

	void OpenHitWindow();
	void CloseHitWindow();
	void SetAttackPhase(EAnanseEnemyAttackPhase NewPhase);

	EAnanseEnemyAttackPhase AttackPhase = EAnanseEnemyAttackPhase::Idle;
	EAnanseAttackOutcome LastOutcome = EAnanseAttackOutcome::Missed;
	bool bResolvedThisSwing = false;
	bool bBeingThrown = false;
	FTimerHandle AttackPhaseTimer;
	FTransform StartTransform;

	double HitFlashUntil = 0.0;
	FTimerHandle HitFlashTimer;

	FTimerHandle RecoveryTimer;
	FTimerHandle FlingTimer;
	FTimerHandle ShieldTimer;
	float ShieldDuration = 1.f;
	double LastComposureLossTime = -1000.0;
	double BrokenSinceTime = 0.0;
	TWeakObjectPtr<AAnanseEnemyBase> FlingTarget;
	TWeakObjectPtr<AActor> FlingInstigator;
	TWeakObjectPtr<AAnanseCharacter> HeldBy;

	bool bAbilitySystemInitialized = false;

	bool bDefeated = false;

	void HandleHealthChanged(const FOnAttributeChangeData& Data);
};
