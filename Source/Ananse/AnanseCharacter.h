// Copyright Epic Games, Inc. All Rights Reserved.

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/Character.h"
#include "Logging/LogMacros.h"
#include "AbilitySystemInterface.h"
#include "AnanseCameraSettings.h"
#include "AnanseCharacter.generated.h"

class USpringArmComponent;
class UCameraComponent;
class UInputAction;
struct FInputActionValue;
class UAbilitySystemComponent;
class UAnanseAttributeSet;
class UAnanseLockOnComponent;
class UAnanseStaffComponent;
class UAnanseSilkPullComponent;
class UAnanseSilkBindComponent;
class UInputMappingContext;

DECLARE_LOG_CATEGORY_EXTERN(LogTemplateCharacter, Log, All);

/**
 *  A simple player-controllable third person character
 *  Implements a controllable orbiting camera
 */
UCLASS(abstract)
class AAnanseCharacter : public ACharacter, public IAbilitySystemInterface
{
	GENERATED_BODY()

	/** Camera boom positioning the camera behind the character */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	USpringArmComponent* CameraBoom;

	/** Follow camera */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	UCameraComponent* FollowCamera;

	/** Ananse's Ability System Component: owns his tricks (abilities), effects and gameplay tags */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAbilitySystemComponent> AbilitySystemComponent;

	/** Health and Composure attributes */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Abilities", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnanseAttributeSet> AttributeSet;

	/** Picks, switches and holds lock-on targets */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnanseLockOnComponent> LockOnComponent;

	/** Throws and recalls the hooked staff */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnanseStaffComponent> StaffComponent;

	/** Placeholder staff in Ananse's hand (hidden while thrown); swings on each light attack */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<USceneComponent> StaffPivot;

	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<class UStaticMeshComponent> HeldStaffMesh;

	/** Silk Bind (Act I): ties enemies, pots and objects together */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnanseSilkBindComponent> SilkBindComponent;

	/** Zips to anchors, yanks enemies, pulls levers */
	UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category="Components", meta = (AllowPrivateAccess = "true"))
	TObjectPtr<UAnanseSilkPullComponent> SilkPullComponent;
	
protected:

	/** Close over-the-shoulder camera values. Used when no CameraSettings asset is set */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera")
	FAnanseCameraConfig CameraConfig;

	/** Optional camera preset asset; overrides CameraConfig when set */
	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera")
	TObjectPtr<UAnanseCameraSettings> CameraSettings;

	/** Toggle lock-on. If empty, a default is created (Middle Mouse / Right Stick press) */
	UPROPERTY(EditAnywhere, Category="Input|Lock-On")
	TObjectPtr<UInputAction> LockOnAction;

	/** Switch lock-on target left. If empty, a default is created (Q / D-pad Left) */
	UPROPERTY(EditAnywhere, Category="Input|Lock-On")
	TObjectPtr<UInputAction> SwitchTargetLeftAction;

	/** Switch lock-on target right. If empty, a default is created (E / D-pad Right) */
	UPROPERTY(EditAnywhere, Category="Input|Lock-On")
	TObjectPtr<UInputAction> SwitchTargetRightAction;

	/** Throw the staff. If empty, a default is created (Right Mouse / Right Trigger) */
	UPROPERTY(EditAnywhere, Category="Input|Staff")
	TObjectPtr<UInputAction> ThrowStaffAction;

	/** Recall the staff. If empty, a default is created (R / Gamepad Y) */
	UPROPERTY(EditAnywhere, Category="Input|Staff")
	TObjectPtr<UInputAction> RecallStaffAction;

	/** Slip (dodge). If empty, a default is created (Left Alt / Gamepad B) */
	UPROPERTY(EditAnywhere, Category="Input|Slip")
	TObjectPtr<UInputAction> SlipAction;

	/** Silk Bind. If empty, a default is created (G / L2) */
	UPROPERTY(EditAnywhere, Category="Input|Silk")
	TObjectPtr<UInputAction> SilkBindAction;

	/** Show / hide the on-screen controls hint. If empty, a default is created (H / Share) */
	UPROPERTY(EditAnywhere, Category="Input|UI")
	TObjectPtr<UInputAction> ToggleHintAction;

	/** Light staff attack. If empty, a default is created (Left Mouse / Gamepad X) */
	UPROPERTY(EditAnywhere, Category="Input|Melee")
	TObjectPtr<UInputAction> LightAttackAction;

	/** Twist finisher. If empty, a default is created (V / Right Bumper) */
	UPROPERTY(EditAnywhere, Category="Input|Twist")
	TObjectPtr<UInputAction> TwistAction;

	UPROPERTY(EditAnywhere, Category="Abilities")
	TSubclassOf<class UGameplayAbility> LightAttackAbilityClass;

	/** Triangle when there's nothing to Twist: the heavy end of a staff string */
	UPROPERTY(EditAnywhere, Category="Abilities")
	TSubclassOf<class UGameplayAbility> HeavyAttackAbilityClass;

	UPROPERTY(EditAnywhere, Category="Abilities")
	TSubclassOf<class UGameplayAbility> TwistAbilityClass;

	/** Slip ability granted on possession */
	UPROPERTY(EditAnywhere, Category="Abilities")
	TSubclassOf<class UGameplayAbility> SlipAbilityClass;

	/** Silk Pull. If empty, a default is created (F / Left Bumper) */
	UPROPERTY(EditAnywhere, Category="Input|Silk")
	TObjectPtr<UInputAction> SilkPullAction;

	/** Mapping context for the lock-on and staff actions. If empty, a default is built from the keys above */
	UPROPERTY(EditAnywhere, Category="Input|Lock-On")
	TObjectPtr<UInputMappingContext> LockOnMappingContext;

	/** Jump lives in our own mapping context (no Blueprint gave one) */
	bool bOwnJumpMapping = false;
	float HoldRepeatTime = 0.f;

	/** Priority the lock-on mapping context is added with */
	UPROPERTY(EditAnywhere, Category="Input|Lock-On")
	int32 LockOnMappingPriority = 1;

protected:

	/** Jump Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* JumpAction;

	/** Move Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MoveAction;

	/** Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* LookAction;

	/** Mouse Look Input Action */
	UPROPERTY(EditAnywhere, Category="Input")
	UInputAction* MouseLookAction;

public:

	/** Constructor */
	AAnanseCharacter();	

protected:

	/** Initialize input action bindings */
	virtual void SetupPlayerInputComponent(class UInputComponent* PlayerInputComponent) override;

	/** Server: initialise the ability system once a controller possesses Ananse */
	virtual void PossessedBy(AController* NewController) override;

	/** Client: initialise the ability system once the player state has replicated */
	virtual void OnRep_PlayerState() override;

	virtual void BeginPlay() override;

	/** Re-adds the lock-on mapping context when a new controller takes over */
	virtual void NotifyControllerChanged() override;

protected:

	/** Called for movement input */
	void Move(const FInputActionValue& Value);

	/** Called for looking input */
	void Look(const FInputActionValue& Value);

	void LockOnPressed();
	void SwitchTargetLeft();
	void SwitchTargetRight();
	void ThrowStaffPressed();
	void RecallStaffPressed();
	void SilkPullPressed();
	void SlipPressed();
	void LightAttackPressed();
	void ToggleHintPressed();
	void SilkBindPressed();
	void TwistPressed();

	/** Give Ananse his abilities (server only, once) */
	void GrantDefaultAbilities();

	/** Strafe around the target while locked; free movement otherwise */
	UFUNCTION()
	void HandleLockOnTargetChanged(AActor* NewTarget, AActor* OldTarget);

	/** Applies CameraSettings (or CameraConfig) to the spring arm and camera */
	UFUNCTION(BlueprintCallable, Category="Camera")
	void ApplyCameraConfig();

	const FAnanseCameraConfig& GetActiveCameraConfig() const;

private:

	/** Creates default lock-on and staff actions, and a mapping context for them if none was assigned */
	void EnsureDefaultLockOnInput();

	void AddLockOnMappingContext();

public:

	/** Handles move inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoMove(float Right, float Forward);

	/** Handles look inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoLook(float Yaw, float Pitch);

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpStart();

	/** Handles jump pressed inputs from either controls or UI interfaces */
	UFUNCTION(BlueprintCallable, Category="Input")
	virtual void DoJumpEnd();

public:

	//~ IAbilitySystemInterface
	virtual UAbilitySystemComponent* GetAbilitySystemComponent() const override;

	UFUNCTION(BlueprintPure, Category="Abilities")
	UAnanseAttributeSet* GetAttributeSet() const { return AttributeSet; }

	UFUNCTION(BlueprintPure, Category="Lock-On")
	UAnanseLockOnComponent* GetLockOnComponent() const { return LockOnComponent; }

	UFUNCTION(BlueprintPure, Category="Staff")
	UAnanseStaffComponent* GetStaffComponent() const { return StaffComponent; }
	/** The staff mesh in Ananse's hand (hidden while the staff is thrown) */
	UStaticMeshComponent* GetHeldStaffMesh() const { return HeldStaffMesh; }

	UFUNCTION(BlueprintPure, Category="Silk")
	UAnanseSilkPullComponent* GetSilkPullComponent() const { return SilkPullComponent; }

	UFUNCTION(BlueprintPure, Category="Silk")
	UAnanseSilkBindComponent* GetSilkBindComponent() const { return SilkBindComponent; }

	/** Try to slip (dodge) now. Returns false on cooldown or if not allowed */
	UFUNCTION(BlueprintCallable, Category="Slip")
	bool TrySlip();

	/** Swing the held staff for combo step 0, 1 or 2 (visual only) */
	void PlayStaffSwing(int32 ComboStep);

	/** The body plays a combo move (Mixamo clip, else Manny's) */
	void PlayComboMove(const struct FAnanseComboMove& Move);

	/**
	 * Swaps the placeholder staff for the Blender staff (if present) and puts it in Body's right hand.
	 * Attacks then play Manny's attack clips instead of the placeholder swing arc.
	 */
	void AttachStaffArt(class USkeletalMeshComponent* Body);

	/** Re-applies the in-hand staff placement (dev tuning: Ananse.StaffHand) */
	void ApplyStaffHandPlacement();

	/** Staff held in the hand socket (art mesh) rather than on the placeholder pivot */
	bool IsStaffInHandSocket() const { return bStaffInHandSocket; }

	/** Shake the camera briefly (Strength in cm) */
	UFUNCTION(BlueprintCallable, Category="Camera")
	void AddCameraShake(float Strength);

	virtual void Tick(float DeltaSeconds) override;

	/** Light staff attack (3-hit combo). Returns false if not allowed right now */
	UFUNCTION(BlueprintCallable, Category="Melee")
	bool TryLightAttack();

	/** Heavy staff attack (Triangle with nothing to Twist). Returns false if not allowed right now */
	UFUNCTION(BlueprintCallable, Category="Melee")
	bool TryHeavyAttack();

	/** Twist finisher on a nearby broken enemy. Returns false if there is none */
	UFUNCTION(BlueprintCallable, Category="Twist")
	bool TryTwist();

	/** Enemy currently held as a Twist shield (nullptr if none) */
	UFUNCTION(BlueprintPure, Category="Twist")
	class AAnanseEnemyBase* GetTwistShield() const { return TwistShield.Get(); }

	void SetTwistShield(class AAnanseEnemyBase* Shield);

	/** If a Twist shield is held, it takes the hit and is released. Returns true if it did */
	bool ConsumeTwistShield();

	/** Melee combo bookkeeping for UAnanseGA_LightAttack */
	int32 MeleeComboIndex = 0;
	int32 LightsInString = 0;
	double LastMeleeTime = -1000.0;
	double LastSlipTime = -1000.0;
	int32 LastMeleeHits = 0;
	FString LastMoveId;

	/** What the last Twist did (for UI and tests) */
	UPROPERTY(BlueprintReadOnly, Category="Twist")
	uint8 LastTwistOutcome = 0;

	/** Debug: ignore all damage (Ananse.God) */
	UFUNCTION(BlueprintPure, Category="Debug")
	bool IsGodMode() const { return bGodMode; }

	void SetGodMode(bool bEnabled) { bGodMode = bEnabled; }

	/** Called by the slip ability when a slip begins */
	void NotifySlipStarted();

	/** Every button control in the default mapping context as (action name, key), for input self-tests */
	TArray<TPair<FString, FKey>> GetButtonBindingsForTest() const;

	/** (Re)map every rebindable button from the player's settings (Settings > Controls) */
	void ApplyButtonBindings(bool bIncludeJump = false);

	/** Where the most recent slip started (used to judge perfect slips) */
	UFUNCTION(BlueprintPure, Category="Slip")
	FVector GetSlipStartLocation() const { return SlipStartLocation; }

private:

	void HandleHealthChanged(const struct FOnAttributeChangeData& Data);

	FVector SlipStartLocation = FVector::ZeroVector;
	double LastFlickSwitchTime = -10.0;
	double LastDamageTime = -100.0;
	float SwingTime = -1.f;
	bool bStaffInHandSocket = false;
	int32 SwingStep = 0;
	float ShakeTime = 0.f;
	float ShakeStrength = 0.f;
	FVector CameraRestLocation = FVector::ZeroVector;
	TWeakObjectPtr<class AAnanseEnemyBase> TwistShield;
	bool bGodMode = false;
	bool bAbilitiesGranted = false;

public:

	/** Big-boss camera: the camera was inside a boss's body last frame (for tests) */
	bool IsCameraInsideBoss() const { return bCameraInsideBoss; }
	/** A boss body lies between Ananse and where the camera wants to be */
	bool IsCameraViewBlocked() const { return bCameraViewBlocked; }
	/** From the camera, a boss body covers Ananse (or the camera is in it) */
	bool IsAnanseHiddenByBoss() const { return bAnanseHiddenByBoss || bCameraInsideBoss; }
	float GetBaseArmLength() const { return GetActiveCameraConfig().ArmLength; }
	float GetBossCameraBlend() const { return BossCamBlend; }

private:
	void UpdateBossCamera(float DeltaSeconds);
	/** Holds Ananse back from edges with no ground below (Ananse.LedgeGuard) */
	void UpdateLedgeGuard();

	/** Where Ananse last stood on dry, solid ground, a second or more ago (samples every 0.25 s, kept for 4 s) */
	void UpdateSafeGround();
	TArray<TPair<float, FVector>> SafeGround;

public:
	/** Dry ground to put Ananse back on when the river throws him out: where he stood about a second before he went in */
	FVector GetBankLocation() const;
	bool HasBankLocation() const { return SafeGround.Num() > 0; }

private:
	float BossCamBlend = 0.f;
	float BossPull = 0.f;
	float BossRaise = 0.f;
	float ClipAdjust = 0.f;
	bool bCameraInsideBoss = false;
	bool bCameraViewBlocked = false;
	bool bAnanseHiddenByBoss = false;

public:
	/** Returns CameraBoom subobject **/
	FORCEINLINE class USpringArmComponent* GetCameraBoom() const { return CameraBoom; }

	/** Returns FollowCamera subobject **/
	FORCEINLINE class UCameraComponent* GetFollowCamera() const { return FollowCamera; }
};

