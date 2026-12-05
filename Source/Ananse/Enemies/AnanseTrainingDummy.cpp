// Legend of Ananse

#include "AnanseTrainingDummy.h"
#include "AnanseArt.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameplayTags.h"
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
			if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Mesh))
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

void AAnanseTrainingDummy::OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase)
{
	switch (NewPhase)
	{
	case EAnanseEnemyAttackPhase::Telegraph: ArmPivot->SetRelativeRotation(FRotator(70.f, 0.f, 0.f)); break;
	case EAnanseEnemyAttackPhase::Window: ArmPivot->SetRelativeRotation(FRotator(-10.f, 0.f, 0.f)); break;
	default: ArmPivot->SetRelativeRotation(FRotator(-70.f, 0.f, 0.f)); break;
	}
	RefreshColor();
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
}

void AAnanseTrainingDummy::RefreshColor()
{
	FLinearColor Color = bBroken ? BrokenColor : (bPinned ? PinnedColor : (GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph ? TelegraphColor : NormalColor));
	if (IsHitFlashing())
	{
		Color = FLinearColor::White;
	}
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
