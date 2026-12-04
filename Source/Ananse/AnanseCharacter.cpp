// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnanseCharacter.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/SpringArmComponent.h"
#include "GameFramework/Controller.h"
#include "EnhancedInputComponent.h"
#include "EnhancedInputSubsystems.h"
#include "InputActionValue.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseLockOnComponent.h"
#include "AnanseStaffComponent.h"
#include "AnanseSilkPullComponent.h"
#include "InputModifiers.h"
#include "AnanseGA_Slip.h"
#include "AnanseGA_LightAttack.h"
#include "AnanseGA_Twist.h"
#include "AnanseEnemyBase.h"
#include "AnanseGameMode.h"
#include "InputAction.h"
#include "InputMappingContext.h"
#include "InputCoreTypes.h"
#include "GameFramework/PlayerController.h"

AAnanseCharacter::AAnanseCharacter()
{
	// Set size for collision capsule
	GetCapsuleComponent()->InitCapsuleSize(42.f, 96.0f);
		
	// Don't rotate when the controller rotates. Let that just affect the camera.
	bUseControllerRotationPitch = false;
	bUseControllerRotationYaw = false;
	bUseControllerRotationRoll = false;

	// Configure character movement
	GetCharacterMovement()->bOrientRotationToMovement = true;
	GetCharacterMovement()->RotationRate = FRotator(0.0f, 500.0f, 0.0f);

	// Note: For faster iteration times these variables, and many more, can be tweaked in the Character Blueprint
	// instead of recompiling to adjust them
	GetCharacterMovement()->JumpZVelocity = 500.f;
	GetCharacterMovement()->AirControl = 0.35f;
	GetCharacterMovement()->MaxWalkSpeed = 500.f;
	GetCharacterMovement()->MinAnalogWalkSpeed = 20.f;
	GetCharacterMovement()->BrakingDecelerationWalking = 2000.f;
	GetCharacterMovement()->BrakingDecelerationFalling = 1500.0f;

	// Create a camera boom (pulls in towards the player if there is a collision)
	CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
	CameraBoom->SetupAttachment(RootComponent);
	CameraBoom->TargetArmLength = 400.0f;
	CameraBoom->bUsePawnControlRotation = true;

	// Create a follow camera
	FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
	FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
	FollowCamera->bUsePawnControlRotation = false;

	// Ability system: Ananse owns and represents his own abilities
	AbilitySystemComponent = CreateDefaultSubobject<UAbilitySystemComponent>(TEXT("AbilitySystemComponent"));
	AbilitySystemComponent->SetIsReplicated(true);
	AbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Mixed);

	AttributeSet = CreateDefaultSubobject<UAnanseAttributeSet>(TEXT("AttributeSet"));

	LockOnComponent = CreateDefaultSubobject<UAnanseLockOnComponent>(TEXT("LockOnComponent"));
	StaffComponent = CreateDefaultSubobject<UAnanseStaffComponent>(TEXT("StaffComponent"));
	SilkPullComponent = CreateDefaultSubobject<UAnanseSilkPullComponent>(TEXT("SilkPullComponent"));

	SlipAbilityClass = UAnanseGA_Slip::StaticClass();
	LightAttackAbilityClass = UAnanseGA_LightAttack::StaticClass();
	TwistAbilityClass = UAnanseGA_Twist::StaticClass();

	// Close over-the-shoulder framing (re-applied in BeginPlay so Blueprint/asset values win)
	ApplyCameraConfig();

	// Note: The skeletal mesh and anim blueprint references on the Mesh component (inherited from Character) 
	// are set in the derived blueprint asset named ThirdPersonCharacter (to avoid direct content references in C++)
}

UAbilitySystemComponent* AAnanseCharacter::GetAbilitySystemComponent() const
{
	return AbilitySystemComponent;
}

void AAnanseCharacter::PossessedBy(AController* NewController)
{
	Super::PossessedBy(NewController);

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
	GrantDefaultAbilities();
}

void AAnanseCharacter::GrantDefaultAbilities()
{
	if (bAbilitiesGranted || !HasAuthority() || !AbilitySystemComponent)
	{
		return;
	}
	bAbilitiesGranted = true;
	AbilitySystemComponent->GetGameplayAttributeValueChangeDelegate(UAnanseAttributeSet::GetHealthAttribute())
		.AddUObject(this, &AAnanseCharacter::HandleHealthChanged);
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : { SlipAbilityClass, LightAttackAbilityClass, TwistAbilityClass })
	{
		if (AbilityClass)
		{
			AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	}
}

void AAnanseCharacter::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue <= 0.f && Data.OldValue > 0.f)
	{
		if (AAnanseGameMode* GameMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>())
		{
			GameMode->HandleAnanseDeath(this, false);
		}
	}
}

bool AAnanseCharacter::TryLightAttack()
{
	return AbilitySystemComponent && LightAttackAbilityClass && AbilitySystemComponent->TryActivateAbilityByClass(LightAttackAbilityClass);
}

bool AAnanseCharacter::TryTwist()
{
	return AbilitySystemComponent && TwistAbilityClass && AbilitySystemComponent->TryActivateAbilityByClass(TwistAbilityClass);
}

void AAnanseCharacter::SetTwistShield(AAnanseEnemyBase* Shield)
{
	TwistShield = Shield;
}

bool AAnanseCharacter::ConsumeTwistShield()
{
	AAnanseEnemyBase* Shield = TwistShield.Get();
	if (!Shield)
	{
		return false;
	}
	Shield->ReleaseFromShield(true);
	return true;
}

void AAnanseCharacter::LightAttackPressed()
{
	TryLightAttack();
}

void AAnanseCharacter::TwistPressed()
{
	TryTwist();
}

bool AAnanseCharacter::TrySlip()
{
	return AbilitySystemComponent && SlipAbilityClass && AbilitySystemComponent->TryActivateAbilityByClass(SlipAbilityClass);
}

void AAnanseCharacter::NotifySlipStarted()
{
	SlipStartLocation = GetActorLocation();
}

void AAnanseCharacter::SlipPressed()
{
	TrySlip();
}

void AAnanseCharacter::OnRep_PlayerState()
{
	Super::OnRep_PlayerState();

	if (AbilitySystemComponent)
	{
		AbilitySystemComponent->InitAbilityActorInfo(this, this);
	}
}

void AAnanseCharacter::BeginPlay()
{
	Super::BeginPlay();

	ApplyCameraConfig();

	if (LockOnComponent)
	{
		LockOnComponent->OnTargetChanged.AddUniqueDynamic(this, &AAnanseCharacter::HandleLockOnTargetChanged);
	}
}

const FAnanseCameraConfig& AAnanseCharacter::GetActiveCameraConfig() const
{
	return CameraSettings ? CameraSettings->Config : CameraConfig;
}

void AAnanseCharacter::ApplyCameraConfig()
{
	const FAnanseCameraConfig& Config = GetActiveCameraConfig();

	if (CameraBoom)
	{
		CameraBoom->TargetArmLength = Config.ArmLength;
		CameraBoom->SocketOffset = Config.ShoulderOffset;
		CameraBoom->TargetOffset = FVector::ZeroVector;
		CameraBoom->SetRelativeLocation(Config.PivotOffset);
		CameraBoom->bEnableCameraLag = Config.bEnablePositionLag;
		CameraBoom->CameraLagSpeed = Config.PositionLagSpeed;
		CameraBoom->CameraLagMaxDistance = Config.MaxPositionLagDistance;
		CameraBoom->bEnableCameraRotationLag = Config.bEnableRotationLag;
		CameraBoom->CameraRotationLagSpeed = Config.RotationLagSpeed;
	}

	if (FollowCamera)
	{
		FollowCamera->SetFieldOfView(Config.FieldOfView);
	}

	if (LockOnComponent)
	{
		LockOnComponent->ControlRotationInterpSpeed = Config.LockOnRotationSpeed;
		LockOnComponent->PitchOffset = Config.LockOnPitchOffset;
	}
}

void AAnanseCharacter::EnsureDefaultLockOnInput()
{
	auto MakeAction = [this](const TCHAR* Name, EInputActionValueType Type = EInputActionValueType::Boolean)
	{
		UInputAction* Action = NewObject<UInputAction>(this, Name, RF_Transient);
		Action->ValueType = Type;
		return Action;
	};

	const bool bBuildContext = (LockOnMappingContext == nullptr);

	// Core controls: normally assigned by a character Blueprint. Create C++ defaults when missing
	// so a Blueprint-free Ananse (AAnansePlayerCharacter) is fully playable.
	const bool bMakeJump = (JumpAction == nullptr);
	const bool bMakeMove = (MoveAction == nullptr);
	const bool bMakeLook = (LookAction == nullptr);
	const bool bMakeMouseLook = (MouseLookAction == nullptr);
	if (bMakeJump) { JumpAction = MakeAction(TEXT("IA_Jump_Default")); }
	if (bMakeMove) { MoveAction = MakeAction(TEXT("IA_Move_Default"), EInputActionValueType::Axis2D); }
	if (bMakeLook) { LookAction = MakeAction(TEXT("IA_Look_Default"), EInputActionValueType::Axis2D); }
	if (bMakeMouseLook) { MouseLookAction = MakeAction(TEXT("IA_MouseLook_Default"), EInputActionValueType::Axis2D); }

	if (!LockOnAction) { LockOnAction = MakeAction(TEXT("IA_LockOn_Default")); }
	if (!SwitchTargetLeftAction) { SwitchTargetLeftAction = MakeAction(TEXT("IA_SwitchTargetLeft_Default")); }
	if (!SwitchTargetRightAction) { SwitchTargetRightAction = MakeAction(TEXT("IA_SwitchTargetRight_Default")); }
	if (!ThrowStaffAction) { ThrowStaffAction = MakeAction(TEXT("IA_ThrowStaff_Default")); }
	if (!RecallStaffAction) { RecallStaffAction = MakeAction(TEXT("IA_RecallStaff_Default")); }
	if (!SilkPullAction) { SilkPullAction = MakeAction(TEXT("IA_SilkPull_Default")); }
	if (!SlipAction) { SlipAction = MakeAction(TEXT("IA_Slip_Default")); }
	if (!LightAttackAction) { LightAttackAction = MakeAction(TEXT("IA_LightAttack_Default")); }
	if (!TwistAction) { TwistAction = MakeAction(TEXT("IA_Twist_Default")); }

	if (bBuildContext)
	{
		LockOnMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_LockOn_Default"), RF_Transient);
		LockOnMappingContext->MapKey(LockOnAction, EKeys::MiddleMouseButton);
		LockOnMappingContext->MapKey(LockOnAction, EKeys::Gamepad_RightThumbstick);
		LockOnMappingContext->MapKey(SwitchTargetLeftAction, EKeys::Q);
		LockOnMappingContext->MapKey(SwitchTargetLeftAction, EKeys::Gamepad_DPad_Left);
		LockOnMappingContext->MapKey(SwitchTargetRightAction, EKeys::E);
		LockOnMappingContext->MapKey(SwitchTargetRightAction, EKeys::Gamepad_DPad_Right);
		LockOnMappingContext->MapKey(ThrowStaffAction, EKeys::RightMouseButton);
		LockOnMappingContext->MapKey(ThrowStaffAction, EKeys::Gamepad_RightTrigger);
		LockOnMappingContext->MapKey(RecallStaffAction, EKeys::R);
		LockOnMappingContext->MapKey(RecallStaffAction, EKeys::Gamepad_FaceButton_Top);
		LockOnMappingContext->MapKey(SilkPullAction, EKeys::F);
		LockOnMappingContext->MapKey(SilkPullAction, EKeys::Gamepad_LeftShoulder);
		LockOnMappingContext->MapKey(SlipAction, EKeys::LeftAlt);
		LockOnMappingContext->MapKey(SlipAction, EKeys::Gamepad_FaceButton_Right);
		LockOnMappingContext->MapKey(LightAttackAction, EKeys::LeftMouseButton);
		LockOnMappingContext->MapKey(LightAttackAction, EKeys::Gamepad_FaceButton_Left);
		LockOnMappingContext->MapKey(TwistAction, EKeys::V);
		LockOnMappingContext->MapKey(TwistAction, EKeys::Gamepad_RightShoulder);

		UInputMappingContext* Context = LockOnMappingContext;
		auto Negate = [Context](bool bX, bool bY)
		{
			UInputModifierNegate* Mod = NewObject<UInputModifierNegate>(Context);
			Mod->bX = bX;
			Mod->bY = bY;
			Mod->bZ = false;
			return Mod;
		};
		auto Swizzle = [Context]()
		{
			UInputModifierSwizzleAxis* Mod = NewObject<UInputModifierSwizzleAxis>(Context);
			Mod->Order = EInputAxisSwizzle::YXZ;
			return Mod;
		};

		if (bMakeJump)
		{
			Context->MapKey(JumpAction, EKeys::SpaceBar);
			Context->MapKey(JumpAction, EKeys::Gamepad_FaceButton_Bottom);
		}
		if (bMakeMove)
		{
			// Move is (X = right, Y = forward)
			Context->MapKey(MoveAction, EKeys::W).Modifiers.Add(Swizzle());
			FEnhancedActionKeyMapping& Back = Context->MapKey(MoveAction, EKeys::S);
			Back.Modifiers.Add(Swizzle());
			Back.Modifiers.Add(Negate(true, true));
			Context->MapKey(MoveAction, EKeys::D);
			Context->MapKey(MoveAction, EKeys::A).Modifiers.Add(Negate(true, false));
			Context->MapKey(MoveAction, EKeys::Gamepad_Left2D);
		}
		if (bMakeLook)
		{
			Context->MapKey(LookAction, EKeys::Gamepad_Right2D).Modifiers.Add(Negate(false, true));
		}
		if (bMakeMouseLook)
		{
			Context->MapKey(MouseLookAction, EKeys::Mouse2D).Modifiers.Add(Negate(false, true));
		}
	}
}

void AAnanseCharacter::AddLockOnMappingContext()
{
	const APlayerController* PC = Cast<APlayerController>(GetController());
	if (!PC || !PC->IsLocalController() || !LockOnMappingContext)
	{
		return;
	}

	if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
	{
		if (!Subsystem->HasMappingContext(LockOnMappingContext))
		{
			Subsystem->AddMappingContext(LockOnMappingContext, LockOnMappingPriority);
		}
	}
}

void AAnanseCharacter::NotifyControllerChanged()
{
	Super::NotifyControllerChanged();

	EnsureDefaultLockOnInput();
	AddLockOnMappingContext();
}

void AAnanseCharacter::LockOnPressed()
{
	if (LockOnComponent)
	{
		LockOnComponent->ToggleLockOn();
	}
}

void AAnanseCharacter::SwitchTargetLeft()
{
	if (LockOnComponent)
	{
		LockOnComponent->SwitchTarget(-1.f);
	}
}

void AAnanseCharacter::SwitchTargetRight()
{
	if (LockOnComponent)
	{
		LockOnComponent->SwitchTarget(1.f);
	}
}

void AAnanseCharacter::ThrowStaffPressed()
{
	if (StaffComponent)
	{
		StaffComponent->ThrowStaff();
	}
}

void AAnanseCharacter::RecallStaffPressed()
{
	if (StaffComponent)
	{
		StaffComponent->RecallStaff();
	}
}

void AAnanseCharacter::SilkPullPressed()
{
	if (SilkPullComponent)
	{
		SilkPullComponent->SilkPull();
	}
}

void AAnanseCharacter::HandleLockOnTargetChanged(AActor* NewTarget, AActor* OldTarget)
{
	const bool bLocked = (NewTarget != nullptr);

	// Locked: face the controller (and so the target) and strafe. Free: turn towards movement.
	GetCharacterMovement()->bOrientRotationToMovement = !bLocked;
	GetCharacterMovement()->bUseControllerDesiredRotation = bLocked;
}

void AAnanseCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
	// Set up action bindings
	if (UEnhancedInputComponent* EnhancedInputComponent = Cast<UEnhancedInputComponent>(PlayerInputComponent)) {

		// Make sure every action exists (C++ defaults fill in anything a Blueprint didn't assign)
		EnsureDefaultLockOnInput();
		
		// Jumping
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Started, this, &ACharacter::Jump);
		EnhancedInputComponent->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);

		// Moving
		EnhancedInputComponent->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AAnanseCharacter::Move);
		EnhancedInputComponent->BindAction(MouseLookAction, ETriggerEvent::Triggered, this, &AAnanseCharacter::Look);

		// Looking
		EnhancedInputComponent->BindAction(LookAction, ETriggerEvent::Triggered, this, &AAnanseCharacter::Look);

		// Lock-on
		EnhancedInputComponent->BindAction(LockOnAction, ETriggerEvent::Started, this, &AAnanseCharacter::LockOnPressed);
		EnhancedInputComponent->BindAction(SwitchTargetLeftAction, ETriggerEvent::Started, this, &AAnanseCharacter::SwitchTargetLeft);
		EnhancedInputComponent->BindAction(SwitchTargetRightAction, ETriggerEvent::Started, this, &AAnanseCharacter::SwitchTargetRight);

		// Staff
		EnhancedInputComponent->BindAction(ThrowStaffAction, ETriggerEvent::Started, this, &AAnanseCharacter::ThrowStaffPressed);
		EnhancedInputComponent->BindAction(RecallStaffAction, ETriggerEvent::Started, this, &AAnanseCharacter::RecallStaffPressed);

		// Silk
		EnhancedInputComponent->BindAction(SilkPullAction, ETriggerEvent::Started, this, &AAnanseCharacter::SilkPullPressed);

		// Slip
		EnhancedInputComponent->BindAction(SlipAction, ETriggerEvent::Started, this, &AAnanseCharacter::SlipPressed);

		// Melee and Twist
		EnhancedInputComponent->BindAction(LightAttackAction, ETriggerEvent::Started, this, &AAnanseCharacter::LightAttackPressed);
		EnhancedInputComponent->BindAction(TwistAction, ETriggerEvent::Started, this, &AAnanseCharacter::TwistPressed);
		AddLockOnMappingContext();
	}
	else
	{
		UE_LOG(LogAnanse, Error, TEXT("'%s' Failed to find an Enhanced Input component! This template is built to use the Enhanced Input system. If you intend to use the legacy system, then you will need to update this C++ file."), *GetNameSafe(this));
	}
}

void AAnanseCharacter::Move(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D MovementVector = Value.Get<FVector2D>();

	// route the input
	DoMove(MovementVector.X, MovementVector.Y);
}

void AAnanseCharacter::Look(const FInputActionValue& Value)
{
	// input is a Vector2D
	FVector2D LookAxisVector = Value.Get<FVector2D>();

	// route the input
	DoLook(LookAxisVector.X, LookAxisVector.Y);
}

void AAnanseCharacter::DoMove(float Right, float Forward)
{
	if (GetController() != nullptr)
	{
		// find out which way is forward
		const FRotator Rotation = GetController()->GetControlRotation();
		const FRotator YawRotation(0, Rotation.Yaw, 0);

		// get forward vector
		const FVector ForwardDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::X);

		// get right vector 
		const FVector RightDirection = FRotationMatrix(YawRotation).GetUnitAxis(EAxis::Y);

		// add movement 
		AddMovementInput(ForwardDirection, Forward);
		AddMovementInput(RightDirection, Right);
	}
}

void AAnanseCharacter::DoLook(float Yaw, float Pitch)
{
	// While locked on, the lock-on component steers the camera
	if (LockOnComponent && LockOnComponent->IsLockedOn())
	{
		return;
	}

	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller
		AddControllerYawInput(Yaw);
		AddControllerPitchInput(Pitch);
	}
}

void AAnanseCharacter::DoJumpStart()
{
	// signal the character to jump
	Jump();
}

void AAnanseCharacter::DoJumpEnd()
{
	// signal the character to stop jumping
	StopJumping();
}
