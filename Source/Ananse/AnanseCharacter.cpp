// Copyright Epic Games, Inc. All Rights Reserved.

#include "AnanseCharacter.h"
#include "AnanseSettings.h"
#include "AnanseNoise.h"
#include "Animation/AnimSequence.h"
#include "Animation/AnimInstance.h"
#include "Components/SkeletalMeshComponent.h"
#include "EngineUtils.h"
#include "AnanseArt.h"
#include "AnanseCombo.h"
#include "Engine/LocalPlayer.h"
#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "AnanseKillVolume.h"
#include "AnanseRiverCurrent.h"
#include "EngineUtils.h"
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
#include "AnanseSilkBindComponent.h"
#include "InputModifiers.h"
#include "AnanseGA_Slip.h"
#include "AnanseGA_LightAttack.h"
#include "AnanseGA_Twist.h"
#include "AnanseEnemyBase.h"
#include "AnanseGameMode.h"
#include "AnanseFeedback.h"
#include "AnansePlayerController.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "UObject/ConstructorHelpers.h"
#include "TimerManager.h"
#include "Materials/MaterialInstanceDynamic.h"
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
	SilkBindComponent = CreateDefaultSubobject<UAnanseSilkBindComponent>(TEXT("SilkBindComponent"));

	// Placeholder staff carried at Ananse's right side
	static ConstructorHelpers::FObjectFinder<UStaticMesh> StaffCylinder(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	StaffPivot = CreateDefaultSubobject<USceneComponent>(TEXT("StaffPivot"));
	StaffPivot->SetupAttachment(GetCapsuleComponent());
	StaffPivot->SetRelativeLocation(FVector(15.f, 38.f, 15.f));
	StaffPivot->SetRelativeRotation(FRotator(-25.f, 0.f, 15.f));
	HeldStaffMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeldStaffMesh"));
	HeldStaffMesh->SetupAttachment(StaffPivot);
	HeldStaffMesh->SetStaticMesh(StaffCylinder.Object);
	HeldStaffMesh->SetRelativeLocation(FVector(0.f, 0.f, 45.f));
	HeldStaffMesh->SetRelativeScale3D(FVector(0.05f, 0.05f, 1.5f));
	HeldStaffMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	HeldStaffMesh->SetCastShadow(false);
	if (UMaterialInterface* Flat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial")))
	{
		HeldStaffMesh->SetMaterial(0, Flat); // tinted gold in BeginPlay
	}
	PrimaryActorTick.bCanEverTick = true;

	SlipAbilityClass = UAnanseGA_Slip::StaticClass();
	LightAttackAbilityClass = UAnanseGA_LightAttack::StaticClass();
	HeavyAttackAbilityClass = UAnanseGA_HeavyAttack::StaticClass();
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
	for (const TSubclassOf<UGameplayAbility>& AbilityClass : { SlipAbilityClass, LightAttackAbilityClass, HeavyAttackAbilityClass, TwistAbilityClass })
	{
		if (AbilityClass)
		{
			AbilitySystemComponent->GiveAbility(FGameplayAbilitySpec(AbilityClass, 1, INDEX_NONE, this));
		}
	}
}

void AAnanseCharacter::HandleHealthChanged(const FOnAttributeChangeData& Data)
{
	if (Data.NewValue < Data.OldValue)
	{
		LastDamageTime = GetWorld()->GetTimeSeconds();
		if (Data.NewValue > 0.f)
		{
			// Ananse flinches from the front (a hard hit snaps the head back)
			AnanseArt::PlayMove(this, Data.OldValue - Data.NewValue >= 20.f ? AnanseArt::EMove::HitHead : AnanseArt::EMove::HitFront, 0.f, 1, 0.05f, 0.25f);
		}
	}
	if (Data.NewValue <= 0.f && Data.OldValue > 0.f)
	{
		if (AAnanseGameMode* GameMode = GetWorld()->GetAuthGameMode<AAnanseGameMode>())
		{
			GameMode->HandleAnanseDeath(this, false);
		}
	}
}

bool AAnanseCharacter::TryHeavyAttack()
{
	return AbilitySystemComponent && HeavyAttackAbilityClass && AbilitySystemComponent->TryActivateAbilityByClass(HeavyAttackAbilityClass);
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
	AnanseNoise::Report(this, GetActorLocation(), 1200.f); // the staff's crack carries
	UE_LOG(LogAnanse, Log, TEXT("INPUT LightAttack"));
	TryLightAttack();
}

void AAnanseCharacter::TwistPressed()
{
	if (!UAnanseGA_Twist::FindTwistTarget(this) && TryHeavyAttack())
	{
		// Nothing to Twist: Triangle is the heavy that ends a staff string (AnanseCombo). A broken boss that can't be
		// Twisted still says what to do instead.
		for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
		{
			const UAbilitySystemComponent* EnemyASC = It->GetAbilitySystemComponent();
			if (!It->IsDefeated() && EnemyASC && EnemyASC->GetNumericAttribute(UAnanseAttributeSet::GetComposureAttribute()) <= 0.f
				&& !It->GetNotTwistableHint().IsEmpty() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 1500.f)
			{
				if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetController()))
				{
					PC->ShowPrompt(It->GetNotTwistableHint(), 5.f);
				}
				break;
			}
		}
		UE_LOG(LogAnanse, Log, TEXT("INPUT Twist (heavy)"));
		return;
	}
	if (!UAnanseGA_Twist::FindTwistTarget(this))
	{
		// Say why nothing happened: a boss that can't be Twisted says what to do instead
		FText Hint;
		for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It && Hint.IsEmpty(); ++It)
		{
			if (!It->IsDefeated() && FVector::Dist(It->GetActorLocation(), GetActorLocation()) < 1500.f)
			{
				Hint = It->GetNotTwistableHint();
			}
		}
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 120.f), Hint.IsEmpty() ? TEXT("BREAK THEIR COMPOSURE FIRST") : TEXT("CAN'T TWIST THIS ONE"), FLinearColor(0.8f, 0.8f, 0.8f), 1.2f);
		AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Denied);
		if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetController()))
		{
			PC->ShowPrompt(Hint.IsEmpty() ? NSLOCTEXT("Ananse", "TwistHow", "Break their Composure first") : Hint, 5.f);
		}
	}
	UE_LOG(LogAnanse, Log, TEXT("INPUT Twist"));
	TryTwist();
}

bool AAnanseCharacter::TrySlip()
{
	return AbilitySystemComponent && SlipAbilityClass && AbilitySystemComponent->TryActivateAbilityByClass(SlipAbilityClass);
}

void AAnanseCharacter::NotifySlipStarted()
{
	AnanseNoise::Report(this, GetActorLocation(), 700.f);
	SlipStartLocation = GetActorLocation();
	LastSlipTime = GetWorld()->GetTimeSeconds();
	AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Slip);

	// The dodge itself: a quick step back on the body (a template clip until the Mixamo dodges arrive)
	// (the clip matches the slip's direction; its root motion is ignored, so the slip's own move decides the distance)
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		const FVector In = GetLastMovementInputVector().GetSafeNormal2D();
		const float Fwd = FVector::DotProduct(In, GetActorForwardVector());
		const float Side = FVector::DotProduct(In, GetActorRightVector());
		const TCHAR* Clip = In.IsNearlyZero() || Fwd < -0.5f ? TEXT("Bwd") : (Fwd > 0.5f ? TEXT("Fwd") : (Side > 0.f ? TEXT("Right") : TEXT("Left")));
		const FString Path = FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Jog/MF_Unarmed_Jog_%s.MF_Unarmed_Jog_%s"), Clip, Clip);
		// Mixamo's dodges (back, left, right; a roll going forward), pinned in place at import, when they're there
		const AnanseArt::EMove Dodge = Clip[0] == TEXT('B') ? AnanseArt::EMove::SlipBack : Clip[0] == TEXT('F') ? AnanseArt::EMove::SlipForward
			: Clip[0] == TEXT('R') ? AnanseArt::EMove::SlipRight : AnanseArt::EMove::SlipLeft;
		if (AnanseArt::PlayMove(this, Dodge, 0.55f, 1, 0.05f, 0.2f))
		{
		}
		else if (UAnimSequence* Step = Cast<UAnimSequence>(AnanseArt::LoadIfPresent(*Path)))
		{
			const TEnumAsByte<ERootMotionMode::Type> Before = Anim->RootMotionMode;
			Anim->SetRootMotionMode(ERootMotionMode::IgnoreRootMotion);
			Anim->PlaySlotAnimationAsDynamicMontage(Step, TEXT("DefaultSlot"), 0.05f, 0.15f, 1.8f, 1, -1.f, 0.f);
			FTimerHandle Restore;
			GetWorldTimerManager().SetTimer(Restore, FTimerDelegate::CreateWeakLambda(this, [this, Before]()
			{
				if (UAnimInstance* A = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr) { A->SetRootMotionMode(Before); }
			}), 0.4f, false);
		}
	}
	// Two faint echoes of Ananse's own body, in his pose, along the dodge (no primitive shapes)
	for (int32 i = 0; i < 2; ++i)
	{
		FTimerHandle Handle;
		GetWorldTimerManager().SetTimer(Handle, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			FActorSpawnParameters Params;
			Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
			if (AAnanseAfterimage* Echo = GetWorld()->SpawnActor<AAnanseAfterimage>(AAnanseAfterimage::StaticClass(), GetActorLocation(), GetActorRotation(), Params))
			{
				Echo->CopyFrom(GetMesh());
			}
		}), 0.001f + i * 0.1f, false);
	}
}

void AAnanseCharacter::PlayComboMove(const FAnanseComboMove& Move)
{
	if (bStaffInHandSocket && !AnanseArt::PlayMove(this, Move.Clip, Move.Duration))
	{
		AnanseArt::PlayAttack(this, Move.FallbackClip, Move.Duration); // Manny's clips when Mixamo's aren't imported
	}
	else if (!bStaffInHandSocket)
	{
		PlayStaffSwing(FMath::Clamp(Move.TuningStep, 0, 2));
	}
}

void AAnanseCharacter::PlayStaffSwing(int32 ComboStep)
{
	if (bStaffInHandSocket)
	{
		// The body swings the staff: Manny's attack clips, the third hit slower and heavier
		AnanseArt::PlayAttack(this, FMath::Clamp(ComboStep, 0, 2), ComboStep == 2 ? 0.6f : 0.45f);
		return;
	}
	SwingTime = 0.f;
	SwingStep = ComboStep;
}

// In-hand staff placement relative to Manny's hand_r socket (tunable live with Ananse.StaffHand)
static FVector GStaffHandOffset(0.f, 0.f, 0.f);
static FRotator GStaffHandRotation(-90.f, 0.f, 0.f); // the staff's foot (-Z) down along the arm
static float GStaffGrip = 55.f; // cm from the staff's foot to the hand

void AAnanseCharacter::AttachStaffArt(USkeletalMeshComponent* Body)
{
	if (!Body || !Body->DoesSocketExist(TEXT("hand_r")))
	{
		return;
	}
	// The cast v2 staff (pivot at the grip) from the hand-prop table; the older staff (pivot at its foot) if that's missing
	const TArray<const AnanseArt::FHandProp*> Props = AnanseArt::HandPropsOf(TEXT("Ananse"));
	UStaticMesh* Staff = Props.Num() > 0 ? AnanseArt::LoadProp(Props[0]->Mesh) : nullptr;
	Staff = Staff ? Staff : AnanseArt::LoadProp(TEXT("SM_AnanseStaff"));
	if (Staff)
	{
		HeldStaffMesh->SetStaticMesh(Staff);
		HeldStaffMesh->EmptyOverrideMaterials();
		HeldStaffMesh->SetRelativeScale3D(FVector(1.f));
	}
	StaffPivot->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_r"));
	bStaffInHandSocket = true;
	ApplyStaffHandPlacement();
}

void AAnanseCharacter::ApplyStaffHandPlacement()
{
	if (!bStaffInHandSocket)
	{
		return;
	}
	StaffPivot->SetRelativeLocationAndRotation(GStaffHandOffset, GStaffHandRotation);
	// The v2 staff's pivot is the grip; the older art staff's is its foot; the placeholder cylinder's is its middle
	const UStaticMesh* Mesh = HeldStaffMesh->GetStaticMesh();
	const bool bGripPivot = Mesh && Mesh->GetName() == TEXT("SM_Ananse_Staff");
	const bool bArtStaff = Mesh && !Mesh->GetName().Contains(TEXT("Cylinder"));
	HeldStaffMesh->SetRelativeLocation(FVector(0.f, 0.f, bGripPivot ? 0.f : (bArtStaff ? -GStaffGrip : 45.f - GStaffGrip)));
}

#if !UE_BUILD_SHIPPING
static FAutoConsoleCommandWithWorldAndArgs GAnanseStaffHandCommand(TEXT("Ananse.StaffHand"),
	TEXT("Ananse.StaffHand X Y Z Pitch Yaw Roll [Grip]: place the in-hand staff relative to hand_r (dev tuning)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() >= 6)
		{
			GStaffHandOffset = FVector(FCString::Atof(*Args[0]), FCString::Atof(*Args[1]), FCString::Atof(*Args[2]));
			GStaffHandRotation = FRotator(FCString::Atof(*Args[3]), FCString::Atof(*Args[4]), FCString::Atof(*Args[5]));
		}
		if (Args.Num() >= 7)
		{
			GStaffGrip = FCString::Atof(*Args[6]);
		}
		for (TActorIterator<AAnanseCharacter> It(World); It; ++It)
		{
			It->ApplyStaffHandPlacement();
		}
		UE_LOG(LogAnanse, Display, TEXT("StaffHand: offset %s rotation %s grip %.0f"), *GStaffHandOffset.ToString(), *GStaffHandRotation.ToString(), GStaffGrip);
	}));
#endif

void AAnanseCharacter::AddCameraShake(float Strength)
{
	Strength *= AnanseSettings::CameraShakeScale();
	if (Strength <= 0.f)
	{
		return;
	}
	ShakeStrength = FMath::Max(ShakeStrength, Strength);
	ShakeTime = 0.35f;
}

static TAutoConsoleVariable<int32> CVarAnanseLedgeGuard(TEXT("Ananse.LedgeGuard"), 1,
	TEXT("1: Ananse can't walk, slip or be knocked off an edge with no ground below it (a death drop). A jump still can."));

void AAnanseCharacter::UpdateLedgeGuard()
{
	// Every death in the tuning runs was a fall: a slip or a knockback mid-fight carried Ananse off an arena
	// edge. Near a drop with no ground under it, the engine's own ledge check holds him back (root motion too)
	UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move)
	{
		return;
	}
	bool bDeathDropNear = false;
	if (CVarAnanseLedgeGuard.GetValueOnGameThread() != 0 && Move->IsMovingOnGround())
	{
		const FVector At = GetActorLocation();
		const float Probe = GetCapsuleComponent()->GetScaledCapsuleRadius() + 70.f;
		FCollisionQueryParams Q(SCENE_QUERY_STAT(AnanseLedgeGuard), false, this);
		for (int32 i = 0; i < 8 && !bDeathDropNear; ++i)
		{
			const float A = i * PI / 4.f;
			const FVector Out = At + FVector(FMath::Cos(A), FMath::Sin(A), 0.f) * Probe;
			FHitResult Hit;
			if (!GetWorld()->LineTraceSingleByChannel(Hit, Out, Out - FVector(0.f, 0.f, 1500.f), ECC_Visibility, Q))
			{
				bDeathDropNear = true; // nothing below at all
			}
			else if (Hit.ImpactPoint.Z < At.Z - 150.f)
			{
				// a step down onto ground inside a kill volume (a pit, the void round an arena)
				for (TActorIterator<AAnanseKillVolume> It(GetWorld()); It && !bDeathDropNear; ++It)
				{
					// only where the landing spot itself is in the volume (not a level-wide one far below)
					bDeathDropNear = It->GetComponentsBoundingBox().ExpandBy(60.f).IsInside(Hit.ImpactPoint);
				}
			}
		}
	}
	Move->bCanWalkOffLedges = !bDeathDropNear;
}

void AAnanseCharacter::UpdateSafeGround()
{
	const float Now = GetWorld()->GetTimeSeconds();
	if (SafeGround.Num() > 0 && Now - SafeGround.Last().Key < 0.25f)
	{
		return;
	}
	const UCharacterMovementComponent* Move = GetCharacterMovement();
	if (!Move || !Move->IsMovingOnGround() || !Move->CurrentFloor.IsWalkableFloor())
	{
		return;
	}
	TArray<AActor*> Rivers;
	GetOverlappingActors(Rivers, AAnanseRiverCurrent::StaticClass());
	if (Rivers.Num() > 0)
	{
		return; // wading isn't dry ground
	}
	SafeGround.Add(TPair<float, FVector>(Now, GetActorLocation()));
	while (SafeGround.Num() > 0 && Now - SafeGround[0].Key > 4.f)
	{
		SafeGround.RemoveAt(0);
	}
}

FVector AAnanseCharacter::GetBankLocation() const
{
	const float Now = GetWorld()->GetTimeSeconds();
	// Newest sample at least a second old: not the very edge he slipped off, but close to where he was
	for (int32 i = SafeGround.Num() - 1; i >= 0; --i)
	{
		if (Now - SafeGround[i].Key >= 1.f)
		{
			return SafeGround[i].Value;
		}
	}
	return SafeGround.Num() > 0 ? SafeGround[0].Value : GetActorLocation();
}

void AAnanseCharacter::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	UpdateBossCamera(DeltaSeconds);
	UpdateLedgeGuard();
	UpdateSafeGround();

	// Held staff: hidden while thrown; swing arc on attacks
	const bool bInHand = !StaffComponent || StaffComponent->HasStaffInHand();
	HeldStaffMesh->SetVisibility(bInHand);
	if (SwingTime >= 0.f && !bStaffInHandSocket)
	{
		const float Duration = SwingStep == 2 ? 0.26f : 0.18f;
		SwingTime += DeltaSeconds;
		const float A = FMath::Clamp(SwingTime / Duration, 0.f, 1.f);
		const float Arc = FMath::Sin(A * PI);
		// Sweep across the front; the third hit is an overhead chop
		const FRotator Rest(-25.f, 0.f, 15.f);
		const FRotator Swing = SwingStep == 2 ? FRotator(-25.f - 80.f * Arc, 0.f, 15.f)
			: FRotator(-25.f - 55.f * Arc, (SwingStep == 0 ? -1.f : 1.f) * 70.f * Arc, 15.f);
		StaffPivot->SetRelativeRotation(A >= 1.f ? Rest : Swing);
		if (A >= 1.f)
		{
			SwingTime = -1.f;
		}
	}

	// Out of combat for 5 s: Health slowly comes back (6 per second)
	if (HasAuthority() && AbilitySystemComponent && GetWorld()->GetTimeSeconds() - LastDamageTime > 5.0)
	{
		const float Health = AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetHealthAttribute());
		const float Max = AbilitySystemComponent->GetNumericAttribute(UAnanseAttributeSet::GetMaxHealthAttribute());
		if (Health > 0.f && Health < Max)
		{
			AbilitySystemComponent->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), FMath::Min(Max, Health + 6.f * DeltaSeconds));
		}
	}

	// Hold-to-repeat setting: a held strike button keeps the combo going
	if (AnanseSettings::Get().bHoldToRepeat && IsLocallyControlled())
	{
		if (const APlayerController* PC = Cast<APlayerController>(GetController()))
		{
			bool bHeld = false;
			for (const FAnanseControl& Control : AnanseSettings::Controls())
			{
				if (Control.Id == TEXT("LightAttack"))
				{
					bHeld = PC->IsInputKeyDown(AnanseSettings::PadKey(Control)) || PC->IsInputKeyDown(AnanseSettings::KeyboardKey(Control)) || PC->IsInputKeyDown(EKeys::LeftMouseButton);
				}
			}
			HoldRepeatTime = bHeld ? HoldRepeatTime + DeltaSeconds : 0.f;
			if (HoldRepeatTime > 0.34f)
			{
				HoldRepeatTime = 0.0001f;
				LightAttackPressed();
			}
		}
	}

	// Camera shake
	if (FollowCamera && ShakeTime > 0.f)
	{
		ShakeTime -= DeltaSeconds;
		const float Fade = FMath::Clamp(ShakeTime / 0.35f, 0.f, 1.f);
		FollowCamera->SetRelativeLocation(FVector(0.f, FMath::FRandRange(-1.f, 1.f), FMath::FRandRange(-1.f, 1.f)) * ShakeStrength * Fade);
		if (ShakeTime <= 0.f)
		{
			FollowCamera->SetRelativeLocation(FVector::ZeroVector);
			ShakeStrength = 0.f;
		}
	}
}

void AAnanseCharacter::SilkBindPressed()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT SilkBind"));
	if (SilkBindComponent)
	{
		SilkBindComponent->Bind();
	}
}

void AAnanseCharacter::ToggleHintPressed()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT ToggleHint"));
	if (AAnansePlayerController* PC = Cast<AAnansePlayerController>(GetController()))
	{
		PC->ToggleControlsHint();
	}
}

void AAnanseCharacter::SlipPressed()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT Slip"));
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

	// Gold placeholder staff (the art staff keeps its own wood and bands)
	UMaterialInstanceDynamic* StaffMID = nullptr;
	if (HeldStaffMesh->GetStaticMesh() && HeldStaffMesh->GetStaticMesh()->GetName().Contains(TEXT("Cylinder")))
	{
		StaffMID = AnanseArt::FlatMID(HeldStaffMesh);
	}
	if (StaffMID)
	{
		StaffMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.75f, 0.15f));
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
	if (!ToggleHintAction) { ToggleHintAction = MakeAction(TEXT("IA_ToggleHint_Default")); }
	if (!SilkBindAction) { SilkBindAction = MakeAction(TEXT("IA_SilkBind_Default")); }

	if (bBuildContext)
	{
		LockOnMappingContext = NewObject<UInputMappingContext>(this, TEXT("IMC_LockOn_Default"), RF_Transient);
		// Controls (keyboard & mouse / PlayStation-style gamepad; UE face buttons map to
		// Bottom = Cross, Right = Circle, Left = Square, Top = Triangle). See README "Controls".
		UInputMappingContext* Map = LockOnMappingContext;
		auto Keys = [Map](UInputAction* Action, std::initializer_list<FKey> InKeys)
		{
			for (const FKey& Key : InKeys)
			{
				Map->MapKey(Action, Key);
			}
		};
		(void)Keys;
		ApplyButtonBindings(bMakeJump);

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

void AAnanseCharacter::ApplyButtonBindings(bool bIncludeJump)
{
	if (!LockOnMappingContext)
	{
		return;
	}
	const TMap<FName, UInputAction*> Actions = {
		{ TEXT("LightAttack"), LightAttackAction }, { TEXT("ThrowStaff"), ThrowStaffAction }, { TEXT("RecallStaff"), RecallStaffAction },
		{ TEXT("SilkPull"), SilkPullAction }, { TEXT("SilkBind"), SilkBindAction }, { TEXT("Slip"), SlipAction }, { TEXT("Twist"), TwistAction },
		{ TEXT("Jump"), JumpAction }, { TEXT("LockOn"), LockOnAction }, { TEXT("SwitchTargetLeft"), SwitchTargetLeftAction },
		{ TEXT("SwitchTargetRight"), SwitchTargetRightAction }, { TEXT("ToggleHint"), ToggleHintAction } };
	for (const FAnanseControl& Control : AnanseSettings::Controls())
	{
		UInputAction* Action = Actions.FindRef(Control.Id);
		if (!Action || (Control.Id == TEXT("Jump") && !bIncludeJump && !bOwnJumpMapping))
		{
			continue;
		}
		if (Control.Id == TEXT("Jump")) { bOwnJumpMapping = true; }
		LockOnMappingContext->UnmapAllKeysFromAction(Action);
		LockOnMappingContext->MapKey(Action, AnanseSettings::PadKey(Control));
		LockOnMappingContext->MapKey(Action, AnanseSettings::KeyboardKey(Control));
		for (const FKey& Extra : Control.Extras)
		{
			LockOnMappingContext->MapKey(Action, Extra);
		}
	}
	if (const APlayerController* PC = Cast<APlayerController>(GetController()))
	{
		if (UEnhancedInputLocalPlayerSubsystem* Subsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(PC->GetLocalPlayer()))
		{
			Subsystem->RequestRebuildControlMappings();
		}
	}
}

TArray<TPair<FString, FKey>> AAnanseCharacter::GetButtonBindingsForTest() const
{
	TArray<TPair<FString, FKey>> Result;
	if (!LockOnMappingContext)
	{
		return Result;
	}
	const TMap<const UInputAction*, FString> Names = {
		{ LightAttackAction, TEXT("LightAttack") }, { ThrowStaffAction, TEXT("ThrowStaff") }, { RecallStaffAction, TEXT("RecallStaff") },
		{ SilkPullAction, TEXT("SilkPull") }, { SlipAction, TEXT("Slip") }, { TwistAction, TEXT("Twist") }, { LockOnAction, TEXT("LockOn") },
		{ SwitchTargetLeftAction, TEXT("SwitchTargetLeft") }, { SwitchTargetRightAction, TEXT("SwitchTargetRight") },
		{ ToggleHintAction, TEXT("ToggleHint") }, { SilkBindAction, TEXT("SilkBind") } };
	for (const FEnhancedActionKeyMapping& Mapping : LockOnMappingContext->GetMappings())
	{
		if (const FString* Name = Names.Find(Mapping.Action.Get()))
		{
			Result.Emplace(*Name, Mapping.Key);
		}
	}
	return Result;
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
	UE_LOG(LogAnanse, Log, TEXT("INPUT LockOn"));
	if (LockOnComponent)
	{
		LockOnComponent->ToggleLockOn();
	}
}

void AAnanseCharacter::SwitchTargetLeft()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT SwitchTargetLeft"));
	if (LockOnComponent)
	{
		LockOnComponent->SwitchTarget(-1.f);
	}
}

void AAnanseCharacter::SwitchTargetRight()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT SwitchTargetRight"));
	if (LockOnComponent)
	{
		LockOnComponent->SwitchTarget(1.f);
	}
}

void AAnanseCharacter::ThrowStaffPressed()
{
	AnanseNoise::Report(this, GetActorLocation(), 1000.f);
	UE_LOG(LogAnanse, Log, TEXT("INPUT ThrowStaff"));
	if (StaffComponent && StaffComponent->ThrowStaff())
	{
		AnanseArt::PlayMove(this, AnanseArt::EMove::Throw, 0.6f, 1, 0.05f, 0.25f);
	}
}

void AAnanseCharacter::RecallStaffPressed()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT RecallStaff"));
	if (StaffComponent)
	{
		StaffComponent->RecallStaff();
	}
}

void AAnanseCharacter::SilkPullPressed()
{
	UE_LOG(LogAnanse, Log, TEXT("INPUT SilkPull"));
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
		EnhancedInputComponent->BindAction(ToggleHintAction, ETriggerEvent::Started, this, &AAnanseCharacter::ToggleHintPressed);
		EnhancedInputComponent->BindAction(SilkBindAction, ETriggerEvent::Started, this, &AAnanseCharacter::SilkBindPressed);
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
	// While locked on, the lock-on component steers the camera; a strong flick switches target
	if (LockOnComponent && LockOnComponent->IsLockedOn())
	{
		const double Now = GetWorld()->GetTimeSeconds();
		const AAnansePlayerController* APC = Cast<AAnansePlayerController>(GetController());
		const float FlickThreshold = (APC && APC->WasLastInputGamepad()) ? 0.75f : 12.f; // stick vs mouse
		if (FMath::Abs(Yaw) > FlickThreshold && Now - LastFlickSwitchTime > 0.45)
		{
			LastFlickSwitchTime = Now;
			LockOnComponent->SwitchTarget(Yaw);
		}
		return;
	}

	if (GetController() != nullptr)
	{
		// add yaw and pitch input to controller (the player's camera speed and invert-Y setting)
		const UAnanseSettingsSave& Settings = AnanseSettings::Get();
		const float Speed = FMath::Clamp(Settings.CameraSensitivity, 0.25f, 2.f);
		AddControllerYawInput(Yaw * Speed);
		AddControllerPitchInput(Pitch * Speed * (Settings.bInvertY ? -1.f : 1.f));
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

static TAutoConsoleVariable<int32> CVarAnanseBossCamera(TEXT("Ananse.BossCamera"), 1,
	TEXT("1: the camera pulls back and rises near big bosses and keeps out of their bodies; 0: off (for comparison)"));

void AAnanseCharacter::UpdateBossCamera(float DeltaSeconds)
{
	if (!CameraBoom || !FollowCamera || !IsLocallyControlled() || !Controller)
	{
		return;
	}
	const FAnanseCameraConfig& Config = GetActiveCameraConfig();
	const bool bOn = CVarAnanseBossCamera.GetValueOnGameThread() != 0;

	// The nearest big body: full effect within 12 m, fading out by 20 m
	float TargetPull = 0.f, TargetRaise = 0.f, Weight = 0.f;
	TArray<FVector4f, TInlineAllocator<128>> Spheres; // bone location + body radius, for bodies close by
	for (TActorIterator<AAnanseEnemyBase> It(GetWorld()); It; ++It)
	{
		if (It->CameraPullBack <= 0.f || It->IsDefeated() || It->IsHidden())
		{
			continue;
		}
		const float Dist = FVector::Dist(It->GetActorLocation(), GetActorLocation());
		const float W = 1.f - FMath::Clamp((Dist - 1200.f) / 800.f, 0.f, 1.f);
		if (W > Weight)
		{
			Weight = W;
			TargetPull = It->CameraPullBack * W;
			TargetRaise = It->CameraRaise * W;
		}
		if (It->CameraBodyRadius > 0.f && Dist < 2500.f)
		{
			TInlineComponentArray<USkeletalMeshComponent*> Meshes(*It);
			for (const USkeletalMeshComponent* Mesh : Meshes)
			{
				if (!Mesh->IsVisible() || !Mesh->GetSkeletalMeshAsset()) { continue; }
				const float R = It->CameraBodyRadius * Mesh->GetComponentScale().GetMax();
				for (int32 b = 0; b < Mesh->GetNumBones(); ++b)
				{
					const FVector L = Mesh->GetBoneLocation(Mesh->GetBoneName(b));
					Spheres.Add(FVector4f((float)L.X, (float)L.Y, (float)L.Z, R));
				}
			}
		}
	}
	if (!bOn)
	{
		TargetPull = TargetRaise = 0.f;
	}
	BossCamBlend = Weight;
	BossPull = FMath::FInterpTo(BossPull, TargetPull, DeltaSeconds, 2.5f);
	BossRaise = FMath::FInterpTo(BossRaise, TargetRaise, DeltaSeconds, 2.5f);

	// Where the camera wants to be, and the first boss body on the way there from Ananse (like the spring
	// arm's own collision, which a skinned body without collision shapes doesn't give)
	const FVector Pivot = GetActorLocation() + Config.PivotOffset;
	const FVector Back = -Controller->GetControlRotation().Vector();
	const float Want = Config.ArmLength + BossPull;
	float Clear = Want;
	bool bBlocked = false;
	for (const FVector4f& S : Spheres)
	{
		const FVector C(S.X, S.Y, S.Z);
		const float T = FVector::DotProduct(C - Pivot, Back);
		if (T <= 0.f || T > Want + S.W) { continue; }
		const float D2 = (Pivot + Back * T - C).SizeSquared();
		if (D2 < S.W * S.W)
		{
			bBlocked = true;
			Clear = FMath::Min(Clear, T - FMath::Sqrt(S.W * S.W - D2) - 25.f);
		}
	}
	// Measured with the camera's real position too, for tests: is it in a body right now?
	const FVector CamLoc = FollowCamera->GetComponentLocation();
	bCameraInsideBoss = false;
	bAnanseHiddenByBoss = false;
	const FVector Eye = GetActorLocation() + FVector(0.f, 0.f, 40.f);
	for (const FVector4f& S : Spheres)
	{
		const FVector C(S.X, S.Y, S.Z);
		if (FVector::DistSquared(C, CamLoc) < S.W * S.W) { bCameraInsideBoss = true; }
		if (FMath::PointDistToSegmentSquared(C, CamLoc, Eye) < FMath::Square(S.W * 0.8f)) { bAnanseHiddenByBoss = true; }
	}
	bCameraViewBlocked = bBlocked;

	if (!bOn)
	{
		CameraBoom->TargetArmLength = Config.ArmLength;
		CameraBoom->SetRelativeLocation(Config.PivotOffset);
		FollowCamera->SetFieldOfView(Config.FieldOfView);
		FollowCamera->SetRelativeRotation(FRotator::ZeroRotator);
		return;
	}
	// Blocked: come in in front of the body at once (never through it), lifted a little; ease back out after
	const float Arm = bBlocked ? FMath::Max(110.f, Clear) : Want;
	ClipAdjust = bBlocked ? FMath::Min(1.f, ClipAdjust + DeltaSeconds * 4.f) : FMath::Max(0.f, ClipAdjust - DeltaSeconds * 1.f);
	const float Current = CameraBoom->TargetArmLength;
	CameraBoom->TargetArmLength = Arm < Current ? Arm : FMath::FInterpTo(Current, Arm, DeltaSeconds, 2.f);
	// Raise in proportion to how far back the camera is (a short arm in front of a body stays low), tilted
	// down a little so Ananse stays in frame
	const float Lift = BossRaise * FMath::Clamp(CameraBoom->TargetArmLength / FMath::Max(1.f, Want), 0.f, 1.f);
	CameraBoom->SetRelativeLocation(Config.PivotOffset + FVector(0.f, 0.f, Lift));
	FollowCamera->SetFieldOfView(Config.FieldOfView + 8.f * (BossPull / 330.f));
	FollowCamera->SetRelativeRotation(FRotator(-0.6f * FMath::RadiansToDegrees(FMath::Atan2(Lift, FMath::Max(100.f, CameraBoom->TargetArmLength))), 0.f, 0.f));
}
