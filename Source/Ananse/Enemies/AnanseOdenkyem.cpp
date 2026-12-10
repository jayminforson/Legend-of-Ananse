// Legend of Ananse

#include "AnanseOdenkyem.h"
#include "AnanseFeedback.h"
#include "AnanseArt.h"
#include "AnanseAttributeSet.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

AAnanseOdenkyem::AAnanseOdenkyem()
{
	CameraPullBack = 120.f;
	CameraRaise = 50.f;
	CameraBodyRadius = 40.f;
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	GetCapsuleComponent()->InitCapsuleSize(70.f, 60.f);
	DisplayName = NSLOCTEXT("Ananse", "Odenkyem", "Odenkyem the Crocodile");
	bIsBoss = true;
	bTwistDefeats = false;
	TwistDamage = 90.f;
	ArtMesh.Reset(); // grey box until the art thread makes him
	KnockbackScale = 0.2f;
	PaleColor = FLinearColor(0.16f, 0.24f, 0.12f);
	TelegraphColor = FLinearColor(0.85f, 0.7f, 0.1f);
	ChaseSpeed = 240.f;
	SightRange = 1300.f;
	LoseInterestRange = 2600.f;
	AttackStartRange = 480.f;
	RecoverTime = 1.0f;
	LockOnHeightOffset = 0.f;
	PatrolOffsets = { FVector(250.f, 0.f, 0.f), FVector(-250.f, 0.f, 0.f) };

	// A long, low body: back, tail and a snout
	auto Part = [this](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Loc, const FVector& Scale, const FRotator& Rot)
	{
		UStaticMeshComponent* C = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		C->SetupAttachment(GetCapsuleComponent());
		C->SetStaticMesh(Mesh);
		C->SetRelativeLocationAndRotation(Loc, Rot);
		C->SetRelativeScale3D(Scale);
		C->SetCollisionEnabled(ECollisionEnabled::NoCollision);
		Parts.Add(C);
	};
	Part(TEXT("CrocBody"), CubeMesh.Object, FVector(0.f, 0.f, -25.f), FVector(2.4f, 0.9f, 0.45f), FRotator::ZeroRotator);
	Part(TEXT("CrocTail"), ConeMesh.Object, FVector(-210.f, 0.f, -35.f), FVector(0.45f, 0.45f, 1.6f), FRotator(90.f, 0.f, 0.f));
	Part(TEXT("CrocSnout"), CubeMesh.Object, FVector(165.f, 0.f, -30.f), FVector(1.1f, 0.5f, 0.28f), FRotator::ZeroRotator);
	Part(TEXT("CrocEyeL"), CubeMesh.Object, FVector(110.f, -22.f, 0.f), FVector(0.12f), FRotator::ZeroRotator);
	Part(TEXT("CrocEyeR"), CubeMesh.Object, FVector(110.f, 22.f, 0.f), FVector(0.12f), FRotator::ZeroRotator);
}

void AAnanseOdenkyem::BeginPlay()
{
	Super::BeginPlay();
	// The crocodile's own shapes are the body
	for (UStaticMeshComponent* Ghost : { BodyMesh.Get(), HeadMesh.Get(), WispMesh.Get(), ClawMesh.Get() })
	{
		Ghost->SetVisibility(false);
	}
	Materials.Reset();
	for (UStaticMeshComponent* P : Parts)
	{
		if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(P))
		{
			Materials.Add(MID);
		}
	}
	RefreshColor();
	ApplyStats();
}

void AAnanseOdenkyem::ApplyStats()
{
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), MaxHealthValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxComposureAttribute(), MaxComposureValue);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), MaxComposureValue);
	}
}

void AAnanseOdenkyem::ResetEnemy()
{
	Super::ResetEnemy();
	AttackCount = 0;
	ApplyStats();
}

bool AAnanseOdenkyem::PerformAttack()
{
	bSignatureAttack = (AttackCount % 4) == 3;
	const bool bNextLunge = !bSignatureAttack && (AttackCount % 2) == 0;
	if (bSignatureAttack)
	{
		// Death roll: the signature - a slow, wide thrash that takes a quarter of Ananse's Health
		TelegraphTime = 1.3f;
		AttackReach = 380.f;
		AttackHalfAngle = 180.f;
		AttackDamage = ShareOfAnanseHealth(0.25f);
		AnanseFeedback::AddNumber(GetWorld(), GetActorLocation() + FVector(0.f, 0.f, 160.f), TEXT("DEATH ROLL - SLIP IT!"), FLinearColor(1.f, 0.15f, 0.1f), 1.3f);
	}
	else if (bNextLunge)
	{
		// The lunge Onini will use: long and narrow - sidestep or slip
		TelegraphTime = 0.85f;
		AttackReach = 600.f;
		AttackHalfAngle = 20.f;
		AttackDamage = 16.f;
	}
	else
	{
		// Snapping bite
		TelegraphTime = 0.55f;
		AttackReach = 260.f;
		AttackHalfAngle = 50.f;
		AttackDamage = 10.f;
	}
	if (!Super::PerformAttack())
	{
		return false;
	}
	bLunge = bNextLunge;
	AttackCount++;
	UE_LOG(LogAnanse, Log, TEXT("Odenkyem winds up a %s"), bSignatureAttack ? TEXT("DEATH ROLL") : (bLunge ? TEXT("LUNGE") : TEXT("bite")));
	return true;
}
