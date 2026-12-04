// Legend of Ananse

#include "AnanseTrainingDummy.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "Ananse.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"
#include "Kismet/GameplayStatics.h"
#include "GameFramework/Pawn.h"

AAnanseTrainingDummy::AAnanseTrainingDummy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	GetCapsuleComponent()->InitCapsuleSize(40.f, 96.f);

	// Body: 100 cm cylinder scaled to a 70 cm wide, 150 cm tall post, standing on the capsule bottom
	BodyMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BodyMesh"));
	BodyMesh->SetupAttachment(GetCapsuleComponent());
	BodyMesh->SetStaticMesh(CylinderMesh.Object);
	BodyMesh->SetRelativeLocation(FVector(0.f, 0.f, -21.f));
	BodyMesh->SetRelativeScale3D(FVector(0.7f, 0.7f, 1.5f));
	BodyMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	HeadMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HeadMesh"));
	HeadMesh->SetupAttachment(GetCapsuleComponent());
	HeadMesh->SetStaticMesh(SphereMesh.Object);
	HeadMesh->SetRelativeLocation(FVector(0.f, 0.f, 75.f));
	HeadMesh->SetRelativeScale3D(FVector(0.45f));
	HeadMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	// Arm: rests down at the side, raised during the wind-up, swung forward in the hit window
	ArmPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ArmPivot"));
	ArmPivot->SetupAttachment(GetCapsuleComponent());
	ArmPivot->SetRelativeLocation(FVector(0.f, 40.f, 40.f));
	ArmPivot->SetRelativeRotation(FRotator(-70.f, 0.f, 0.f));

	ArmMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ArmMesh"));
	ArmMesh->SetupAttachment(ArmPivot);
	ArmMesh->SetStaticMesh(CubeMesh.Object);
	ArmMesh->SetRelativeLocation(FVector(55.f, 0.f, 0.f));
	ArmMesh->SetRelativeScale3D(FVector(1.1f, 0.15f, 0.15f));
	ArmMesh->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);

	// The capsule is the hit volume for the staff and line-of-sight checks
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	// A dummy never moves on its own
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void AAnanseTrainingDummy::BeginPlay()
{
	Super::BeginPlay();

	for (UStaticMeshComponent* Mesh : { BodyMesh.Get(), HeadMesh.Get(), ArmMesh.Get() })
	{
		if (Mesh)
		{
			if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
			{
				Materials.Add(MID);
			}
		}
	}
	RefreshColor();

	OnComposureBrokenChanged.AddUniqueDynamic(this, &AAnanseTrainingDummy::HandleBrokenChanged);

	if (bAttacks)
	{
		GetWorldTimerManager().SetTimer(AttackLoopTimer, this, &AAnanseTrainingDummy::ScheduledAttack, AttackInterval, true);
	}
}

void AAnanseTrainingDummy::ScheduledAttack()
{
	if (bAttacks)
	{
		PerformAttack();
	}
}

bool AAnanseTrainingDummy::IsInReach(const FVector& Point) const
{
	FVector To = Point - GetActorLocation();
	if (FMath::Abs(To.Z) > 150.f)
	{
		return false;
	}
	To.Z = 0.f;
	if (To.Size() > AttackReach)
	{
		return false;
	}
	const float CosHalf = FMath::Cos(FMath::DegreesToRadians(AttackHalfAngle));
	return To.IsNearlyZero() || FVector::DotProduct(GetActorForwardVector(), To.GetSafeNormal()) >= CosHalf;
}

bool AAnanseTrainingDummy::PerformAttack()
{
	if (IsAttacking() || IsDefeated() || bPinned)
	{
		return false;
	}

	// Turn to face the player for the swing
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		FVector To = Player->GetActorLocation() - GetActorLocation();
		To.Z = 0.f;
		if (!To.IsNearlyZero())
		{
			SetActorRotation(To.Rotation());
		}
	}

	AttackPhase = EPhase::Telegraph;
	bResolvedThisSwing = false;
	LastOutcome = EAnanseAttackOutcome::Missed;
	ArmPivot->SetRelativeRotation(FRotator(70.f, 0.f, 0.f));
	RefreshColor();
	GetWorldTimerManager().SetTimer(AttackPhaseTimer, this, &AAnanseTrainingDummy::OpenHitWindow, TelegraphTime, false);
	return true;
}

void AAnanseTrainingDummy::OpenHitWindow()
{
	AttackPhase = EPhase::Window;
	ArmPivot->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f));
	SetActorTickEnabled(true);
	Tick(0.f); // check straight away
	GetWorldTimerManager().SetTimer(AttackPhaseTimer, this, &AAnanseTrainingDummy::CloseHitWindow, HitWindowTime, false);
}

void AAnanseTrainingDummy::CloseHitWindow()
{
	AttackPhase = EPhase::Idle;
	SetActorTickEnabled(false);
	ArmPivot->SetRelativeRotation(FRotator(-70.f, 0.f, 0.f));
	RefreshColor();
}

void AAnanseTrainingDummy::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	if (AttackPhase != EPhase::Window || bResolvedThisSwing || IsDefeated())
	{
		return;
	}
	APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0);
	if (!Player)
	{
		return;
	}
	const EAnanseAttackOutcome Outcome = AnanseCombat::ResolveEnemyAttack(this, Player, AttackDamage,
		[this](const FVector& Point) { return IsInReach(Point); }, PerfectSlip);
	if (Outcome != EAnanseAttackOutcome::Missed)
	{
		bResolvedThisSwing = true;
		LastOutcome = Outcome;
	}
}

void AAnanseTrainingDummy::OnPinnedChanged(bool bInPinned)
{
	Super::OnPinnedChanged(bInPinned);
	bPinned = bInPinned;
	UE_LOG(LogAnanse, Log, TEXT("%s %s"), *GetName(), bPinned ? TEXT("pinned") : TEXT("no longer pinned"));
	RefreshColor();
}

void AAnanseTrainingDummy::HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bInBroken)
{
	bBroken = bInBroken;
	UE_LOG(LogAnanse, Log, TEXT("%s Composure %s"), *GetName(), bBroken ? TEXT("BROKEN - open to Twist") : TEXT("recovered"));
	RefreshColor();

	if (bBroken && ComposureResetDelay > 0.f)
	{
		GetWorldTimerManager().SetTimer(ResetTimer, this, &AAnanseTrainingDummy::ResetComposure, ComposureResetDelay, false);
	}
}

void AAnanseTrainingDummy::ResetComposure()
{
	UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	if (ASC && HasAuthority())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), ASC->GetNumericAttribute(UAnanseAttributeSet::GetMaxComposureAttribute()));
	}
}

void AAnanseTrainingDummy::RefreshColor()
{
	const FLinearColor Color = bBroken ? BrokenColor : (bPinned ? PinnedColor : (AttackPhase == EPhase::Telegraph ? TelegraphColor : NormalColor));
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
