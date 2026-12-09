// Legend of Ananse

#include "AnanseGraveKeeper.h"
#include "AnanseArt.h"
#include "Engine/StaticMesh.h"
#include "AnanseAttributeSet.h"
#include "AnanseGameplayTags.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "TimerManager.h"
#include "Components/PointLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAnanseGraveKeeper::AAnanseGraveKeeper()
{
	// Half again as big as a hungry ghost
	GetCapsuleComponent()->SetRelativeScale3D(FVector(1.5f));
	ChaseSpeed = 300.f;
	AttackStartRange = 260.f;
	SightRange = 1800.f;
	RecoverTime = 0.9f;
	PaleColor = FLinearColor(0.06f, 0.28f, 0.14f); // dark green
	// A grave lantern held out in front
	static ConstructorHelpers::FObjectFinder<UStaticMesh> LanternSphere(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	LanternMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LanternMesh"));
	LanternMesh->SetupAttachment(GetCapsuleComponent());
	LanternMesh->SetStaticMesh(LanternSphere.Object);
	LanternMesh->SetRelativeLocation(FVector(45.f, -35.f, 20.f));
	LanternMesh->SetRelativeScale3D(FVector(0.22f));
	LanternMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	LanternLight = CreateDefaultSubobject<UPointLightComponent>(TEXT("LanternLight"));
	LanternLight->SetupAttachment(LanternMesh);
	LanternLight->SetIntensity(2500.f); // softer: at 8000 it bathed him and the ground in green
	LanternLight->SetAttenuationRadius(900.f);
	LanternLight->SetLightColor(FLinearColor(0.5f, 1.f, 0.4f));
	TelegraphColor = FLinearColor(0.45f, 0.05f, 0.6f);
	LockOnHeightOffset = 70.f;
	DisplayName = NSLOCTEXT("Ananse", "GraveKeeper", "Grave-Keeper Wraith");
	bIsBoss = true;

	ArtMesh = FSoftObjectPath(AnanseArt::GraveKeeper);
	ArtMeshScale = 1.21f;
	ArtRimColor = FLinearColor(0.25f, 1.f, 0.4f); // grave-light green
	KnockbackScale = 0.f; // too big to shove
	bTwistDefeats = false; // a Twist hurts it badly instead
	TwistDamage = 110.f;
}

void AAnanseGraveKeeper::BeginPlay()
{
	Super::BeginPlay();
	if (bUsingArtMesh)
	{
		ApplyStats();
		return;
	}
	if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(LanternMesh))
	{
		MID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.6f, 1.f, 0.4f));
	}
	ApplyStats();
}

void AAnanseGraveKeeper::OnArtMeshApplied()
{
	// The grave lantern in the left hand (its green light comes with it), the burial hoe in the right
	if (UStaticMesh* Lantern = AnanseArt::LoadProp(TEXT("SM_GraveKeeperLantern")))
	{
		LanternMesh->SetStaticMesh(Lantern);
		LanternMesh->EmptyOverrideMaterials();
		LanternMesh->AttachToComponent(GetMesh(), FAttachmentTransformRules::KeepRelativeTransform, TEXT("hand_l"));
		LanternMesh->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -30.f), FRotator::ZeroRotator);
		LanternMesh->SetRelativeScale3D(FVector(1.f));
		LanternLight->SetRelativeLocation(FVector(0.f, 0.f, 15.f));
	}
	AttachHandProp(TEXT("SM_GraveKeeperHoe"), TEXT("hand_r"), FVector(0.f, 0.f, -60.f), FRotator::ZeroRotator);
}

int32 AAnanseGraveKeeper::GetAttackClip() const
{
	// Called as the wind-up starts, before PerformAttack has counted this attack
	const bool bThisIsSlam = SlamEvery > 0 && ((AttackCount + 1) % SlamEvery) == 0;
	return bThisIsSlam ? 3 : 2;
}

void AAnanseGraveKeeper::ApplyStats()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxComposureAttribute(), MaxComposureValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), MaxComposureValue);
	}
}

void AAnanseGraveKeeper::ResetEnemy()
{
	Super::ResetEnemy();
	AttackCount = 0;
	ApplyStats();
}

bool AAnanseGraveKeeper::PerformAttack()
{
	const bool bNextIsSlam = SlamEvery > 0 && ((AttackCount + 1) % SlamEvery) == 0;
	if (bNextIsSlam)
	{
		// Grave slam: long wind-up, hits all around, too wide to walk out of - slip it
		TelegraphTime = 1.0f;
		AttackReach = 600.f;
		AttackHalfAngle = 180.f;
		AttackDamage = 24.f;
	}
	else
	{
		// Claw swipe
		TelegraphTime = 0.6f;
		AttackReach = 300.f;
		AttackHalfAngle = 70.f;
		AttackDamage = 12.f;
	}
	if (!Super::PerformAttack())
	{
		return false;
	}
	bSlam = bNextIsSlam;
	AttackCount++;
	UE_LOG(LogAnanse, Log, TEXT("%s winds up a %s"), *GetName(), bSlam ? TEXT("GRAVE SLAM") : TEXT("claw swipe"));
	return true;
}

void AAnanseGraveKeeper::OnPinnedChanged(bool bPinned)
{
	Super::OnPinnedChanged(bPinned);
	if (bPinned)
	{
		GetWorldTimerManager().SetTimer(PinResistTimer, FTimerDelegate::CreateWeakLambda(this, [this]()
		{
			if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
			{
				ASC->RemoveActiveEffectsWithGrantedTags(FGameplayTagContainer(AnanseGameplayTags::State_Pinned));
				UE_LOG(LogAnanse, Log, TEXT("%s shrugs off the pin"), *GetName());
			}
		}), PinResistTime, false);
	}
}
