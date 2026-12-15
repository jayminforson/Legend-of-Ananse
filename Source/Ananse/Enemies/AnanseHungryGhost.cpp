// Legend of Ananse

#include "AnanseHungryGhost.h"
#include "AnanseFeedback.h"
#include "Misc/Paths.h"
#include "Kismet/GameplayStatics.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/SkeletalMeshComponent.h"
#include "AnanseArt.h"
#include "AnanseGhostAIController.h"
#include "AnanseGameplayTags.h"
#include "Ananse.h"
#include "AbilitySystemComponent.h"
#include "AnanseAttributeSet.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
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
	AttackDamage = 8.f;

	ArtMesh = FSoftObjectPath(AnanseArt::HungryGhost);
	ArtMeshScale = 1.03f;

	AIControllerClass = AAnanseGhostAIController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;
}

void AAnanseHungryGhost::BeginPlay()
{
	Super::BeginPlay();
	HomeLocation = GetActorLocation();
	// Ordinary ghosts (subclasses set their own after this): Composure breaks in about 6 staff blows, Health
	// goes in about 8, so a fight is 20-60 s and the broken window is there for a Twist
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), 50.f);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 50.f);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxComposureAttribute(), 40.f);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), 40.f);
	}

	bUsingArtMesh = ArtMesh.IsValid() && AnanseArt::ApplyCharacterMesh(this, *ArtMesh.ToString(), ArtMeshScale);
	if (bUsingArtMesh)
	{
		// Real body: hide the shapes; state colours show as a rim light over the art
		for (UStaticMeshComponent* Mesh : { BodyMesh.Get(), HeadMesh.Get(), WispMesh.Get(), ClawMesh.Get() })
		{
			Mesh->SetVisibility(false);
			Mesh->SetHiddenInGame(true);
		}
		if (UMaterialInstanceDynamic* Rim = AnanseArt::AddRimOverlay(this, ArtRimColor))
		{
			Materials.Add(Rim);
		}
		OnArtMeshApplied();
	}
	else
	{
		for (UStaticMeshComponent* Mesh : { BodyMesh.Get(), HeadMesh.Get(), WispMesh.Get(), ClawMesh.Get() })
		{
			if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Mesh))
			{
				Materials.Add(MID);
			}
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
	if (bUsingArtMesh && NewPhase == EAnanseEnemyAttackPhase::Telegraph)
	{
		// The telegraph is heard, not glowed: a low wind-up whoosh with the clip's wind-up
		AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Swing, 0.45f);
		// The wind-up and swing of the clip span the telegraph and the hit window
		AnanseArt::PlayAttack(this, GetAttackClip(), TelegraphTime + HitWindowTime + 0.25f);
		++SwingCount;
	}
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
	// Dazed: the broken body sags to one side (the HUD shows TWIST over it)
	if (bTwistable && GetMesh() && !AnanseArt::MoveClip(AnanseArt::EMove::Stunned)) // the stunned clip replaces the sag
	{
		if (bBroken && !bSagging) { GetMesh()->AddRelativeRotation(FRotator(0.f, 0.f, 14.f)); GetMesh()->AddRelativeLocation(FVector(0.f, 0.f, -8.f)); bSagging = true; }
		else if (!bBroken && bSagging) { GetMesh()->AddRelativeRotation(FRotator(0.f, 0.f, -14.f)); GetMesh()->AddRelativeLocation(FVector(0.f, 0.f, 8.f)); bSagging = false; }
	}
}

void AAnanseHungryGhost::ResetEnemy()
{
	Super::ResetEnemy();
	bAware = false;
	SetGhostState(EAnanseGhostState::Patrol);
	RefreshColor();
}

void AAnanseHungryGhost::OnArtMeshApplied()
{
	// Whatever this character carries (a hungry ghost: its begging bowl; the herald: drum and rattle), by the art
	// folder its mesh comes from (.../Characters/<Owner>/SKM_<Owner>)
	const FString Owner = FPaths::GetBaseFilename(FPaths::GetPath(ArtMesh.GetLongPackageName()));
	AnanseArt::AttachHandProps(GetMesh(), *Owner);
}

int32 AAnanseHungryGhost::GetAttackClip() const
{
	return SwingCount % 2;
}

UStaticMeshComponent* AAnanseHungryGhost::AttachHandProp(const TCHAR* PropName, FName Socket, const FVector& Offset, const FRotator& Rotation)
{
	UStaticMesh* Prop = AnanseArt::LoadProp(PropName);
	if (!Prop || !GetMesh()->DoesSocketExist(Socket))
	{
		return nullptr;
	}
	UStaticMeshComponent* Comp = NewObject<UStaticMeshComponent>(this, *FString::Printf(TEXT("Prop_%s"), PropName));
	Comp->SetStaticMesh(Prop);
	Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	Comp->SetupAttachment(GetMesh(), Socket);
	Comp->SetRelativeLocationAndRotation(Offset, Rotation);
	Comp->RegisterComponent();
	return Comp;
}

void AAnanseHungryGhost::RefreshColor()
{
	const UAbilitySystemComponent* ASC = GetAbilitySystemComponent();
	FLinearColor Color = bUsingArtMesh ? ArtRimColor : PaleColor;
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
		Color = TelegraphColor;
	}
	if (IsHitFlashing())
	{
		Color = FLinearColor::White;
	}
	// The art body stays natural: no outline glow for wind-ups, pins or stuns (the attack clip's wind-up and a whoosh
	// read the telegraph). A hit is a brief, faint warm tint; only "open to Twist" (a move the player must see) keeps
	// a faint rim
	float ArtStrength = 0.f;
	FLinearColor ArtColor = Color;
	if (IsHitFlashing())
	{
		ArtStrength = 0.18f;
		ArtColor = FLinearColor(1.f, 0.85f, 0.7f);
	}
	else if (IsOpenToTwist())
	{
		ArtStrength = 0.25f;
	}
	for (UMaterialInstanceDynamic* MID : Materials)
	{
		MID->SetVectorParameterValue(TEXT("Color"), bUsingArtMesh ? ArtColor : Color);
		if (bUsingArtMesh)
		{
			MID->SetScalarParameterValue(TEXT("Strength"), ArtStrength);
		}
	}
}

void AAnanseHungryGhost::PlayHitReaction(const FVector& FromLocation, float Amount)
{
	if (!bUsingArtMesh || IsAttacking() || IsDefeated())
	{
		return;
	}
	// Which side the blow came from picks the clip; heavy blows get the heavy flinch
	FVector To = FromLocation - GetActorLocation();
	To.Z = 0.f;
	const float Front = FVector::DotProduct(To.GetSafeNormal(), GetActorForwardVector());
	const TCHAR* Clip = Amount >= 25.f ? TEXT("MM_HitReact_Front_Hvy_01") : (Front < -0.3f ? TEXT("MM_HitReact_Back_Med_01")
		: (Amount >= 12.f ? TEXT("MM_HitReact_Front_Med_01") : TEXT("MM_HitReact_Front_Lgt_01")));
	const FString Path = FString::Printf(TEXT("/Game/Characters/Mannequins/Anims/Rifle/HitReact/%s.%s"), Clip, Clip);
	if (UAnimInstance* Anim = GetMesh() ? GetMesh()->GetAnimInstance() : nullptr)
	{
		if (UAnimSequence* Seq = Cast<UAnimSequence>(AnanseArt::LoadIfPresent(*Path)))
		{
			Anim->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.05f, 0.2f, 1.2f);
		}
	}
}

void AAnanseHungryGhost::OnStruck(float Amount)
{
	if (const APawn* Player = UGameplayStatics::GetPlayerPawn(this, 0))
	{
		PlayHitReaction(Player->GetActorLocation(), Amount);
		// Struck from out of sight: now it knows
		bAware = true;
		LastKnownPlayerLocation = Player->GetActorLocation();
	}
}
