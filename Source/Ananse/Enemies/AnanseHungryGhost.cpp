// Legend of Ananse

#include "AnanseHungryGhost.h"
#include "AnanseGhostAIController.h"
#include "AnanseGameplayTags.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	const FLinearColor GhostPale(0.78f, 0.86f, 0.95f);
	const FLinearColor GhostTelegraph(0.75f, 0.1f, 0.35f);
	const FLinearColor GhostBroken(1.f, 0.75f, 0.05f);
	const FLinearColor GhostPinned(0.1f, 0.35f, 0.9f);
	const FLinearColor GhostStunned(0.45f, 0.48f, 0.55f);
}

AAnanseHungryGhost::AAnanseHungryGhost()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CubeMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));

	GetCapsuleComponent()->InitCapsuleSize(38.f, 90.f);
	GetCapsuleComponent()->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);

	auto MakePart = [this](const TCHAR* Name, UStaticMesh* Mesh, const FVector& Loc, const FVector& Scale, const FRotator& Rot, USceneComponent* Parent)
	{
		UStaticMeshComponent* Part = CreateDefaultSubobject<UStaticMeshComponent>(Name);
		Part->SetupAttachment(Parent);
		Part->SetStaticMesh(Mesh);
		Part->SetRelativeLocation(Loc);
		Part->SetRelativeRotation(Rot);
		Part->SetRelativeScale3D(Scale);
		Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
		Part->SetCastShadow(false);
		return Part;
	};

	// Stretched pale body hovering a little, a head, and a wisp trailing to the floor
	BodyMesh = MakePart(TEXT("BodyMesh"), SphereMesh.Object, FVector(0.f, 0.f, 5.f), FVector(0.7f, 0.65f, 1.15f), FRotator::ZeroRotator, GetCapsuleComponent());
	HeadMesh = MakePart(TEXT("HeadMesh"), SphereMesh.Object, FVector(8.f, 0.f, 70.f), FVector(0.42f), FRotator::ZeroRotator, GetCapsuleComponent());
	WispMesh = MakePart(TEXT("WispMesh"), ConeMesh.Object, FVector(-10.f, 0.f, -55.f), FVector(0.45f, 0.45f, 0.7f), FRotator(180.f, 0.f, 0.f), GetCapsuleComponent());

	ClawPivot = CreateDefaultSubobject<USceneComponent>(TEXT("ClawPivot"));
	ClawPivot->SetupAttachment(GetCapsuleComponent());
	ClawPivot->SetRelativeLocation(FVector(10.f, 38.f, 35.f));
	ClawPivot->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f));
	ClawMesh = MakePart(TEXT("ClawMesh"), CubeMesh.Object, FVector(50.f, 0.f, 0.f), FVector(1.f, 0.1f, 0.25f), FRotator::ZeroRotator, ClawPivot);

	UCharacterMovementComponent* Move = GetCharacterMovement();
	Move->bCanWalkOffLedges = false;              // avoids the pit edge unless yanked or thrown
	Move->bOrientRotationToMovement = true;
	Move->RotationRate = FRotator(0.f, 360.f, 0.f);
	Move->MaxWalkSpeed = PatrolSpeed;
	bUseControllerRotationYaw = false;

	TelegraphTime = 0.7f;
	HitWindowTime = 0.2f;
	AttackReach = 230.f;
	AttackHalfAngle = 70.f;
	AttackDamage = 12.f;

	AIControllerClass = AAnanseGhostAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AAnanseHungryGhost::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();

	for (UStaticMeshComponent* Mesh : { BodyMesh.Get(), HeadMesh.Get(), WispMesh.Get(), ClawMesh.Get() })
	{
		if (UMaterialInstanceDynamic* MID = Mesh->CreateAndSetMaterialInstanceDynamic(0))
		{
			Materials.Add(MID);
		}
	}
	OnComposureBrokenChanged.AddUniqueDynamic(this, &AAnanseHungryGhost::HandleBrokenChanged);
	RefreshColor();
}

void AAnanseHungryGhost::SetGhostState(EAnanseGhostState NewState)
{
	if (GhostState == NewState)
	{
		return;
	}
	UE_LOG(LogAnanse, Log, TEXT("%s: %s -> %s"), *GetName(), *UEnum::GetValueAsString(GhostState), *UEnum::GetValueAsString(NewState));
	GhostState = NewState;
	GetCharacterMovement()->MaxWalkSpeed = (NewState == EAnanseGhostState::Patrol) ? PatrolSpeed : ChaseSpeed;
	RefreshColor();
}

void AAnanseHungryGhost::OnAttackPhaseChanged(EAnanseEnemyAttackPhase NewPhase)
{
	switch (NewPhase)
	{
	case EAnanseEnemyAttackPhase::Telegraph: ClawPivot->SetRelativeRotation(FRotator(65.f, -20.f, 0.f)); break;
	case EAnanseEnemyAttackPhase::Window: ClawPivot->SetRelativeRotation(FRotator(-5.f, 35.f, 0.f)); break;
	default: ClawPivot->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f)); break;
	}
	RefreshColor();
}

void AAnanseHungryGhost::OnPinnedChanged(bool bPinned)
{
	Super::OnPinnedChanged(bPinned);
	RefreshColor();
}

void AAnanseHungryGhost::HandleBrokenChanged(AAnanseEnemyBase* Enemy, bool bBroken)
{
	RefreshColor();
}

void AAnanseHungryGhost::ResetEnemy()
{
	Super::ResetEnemy();
	bAware = false;
	SetGhostState(EAnanseGhostState::Patrol);
	RefreshColor();
}

void AAnanseHungryGhost::RefreshColor()
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	FLinearColor Color = GhostPale;
	if (IsOpenToTwist())
	{
		Color = GhostBroken;
	}
	else if (ASC && ASC->HasMatchingGameplayTag(AnanseGameplayTags::State_Pinned))
	{
		Color = GhostPinned;
	}
	else if (GhostState == EAnanseGhostState::Stunned)
	{
		Color = GhostStunned;
	}
	else if (GetAttackPhase() == EAnanseEnemyAttackPhase::Telegraph)
	{
		Color = GhostTelegraph;
	}
	if (IsHitFlashing())
	{
		Color = FLinearColor::White;
	}
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetVectorParameterValue(TEXT("Color"), Color);
	}
}
