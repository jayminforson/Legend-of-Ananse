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

AAnanseTrainingDummy::AAnanseTrainingDummy()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));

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

	// The capsule is the hit volume for the staff and line-of-sight checks
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	// A dummy never moves on its own
	AutoPossessAI = EAutoPossessAI::Disabled;
}

void AAnanseTrainingDummy::BeginPlay()
{
	Super::BeginPlay();

	for (UStaticMeshComponent* Mesh : { BodyMesh.Get(), HeadMesh.Get() })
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
	const FLinearColor Color = bBroken ? BrokenColor : (bPinned ? PinnedColor : NormalColor);
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
