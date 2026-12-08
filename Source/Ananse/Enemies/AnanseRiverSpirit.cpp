// Legend of Ananse

#include "AnanseRiverSpirit.h"
#include "AnanseArt.h"
#include "AnanseAttributeSet.h"
#include "AbilitySystemComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"

AAnanseRiverSpirit::AAnanseRiverSpirit()
{
	DisplayName = NSLOCTEXT("Ananse", "RiverSpirit", "River Spirit");
	ArtMesh = FSoftObjectPath(AnanseArt::RiverSpirit); // 1.9 m (shapes if the art is missing)
	ArtMeshScale = 1.09f;
	ArtRimColor = FLinearColor(0.25f, 0.65f, 1.f);
	PaleColor = FLinearColor(0.2f, 0.55f, 0.75f);
	TelegraphColor = FLinearColor(0.05f, 0.15f, 0.6f);
	TelegraphTime = 0.7f;
	AttackReach = 340.f;
	AttackHalfAngle = 50.f;
	AttackDamage = 12.f;
	AttackStartRange = 280.f;
	ChaseSpeed = 300.f;
}

AAnanseYoungSnake::AAnanseYoungSnake()
{
	DisplayName = NSLOCTEXT("Ananse", "YoungSnake", "Young Snake");
	ArtMesh = FSoftObjectPath(AnanseArt::OniniBrood); // 1.45 m (shapes if the art is missing)
	ArtMeshScale = 0.81f;
	ArtRimColor = FLinearColor(0.8f, 0.65f, 0.2f);
	GetCapsuleComponent()->SetRelativeScale3D(FVector(0.55f));
	PaleColor = FLinearColor(0.35f, 0.3f, 0.12f);
	TelegraphColor = FLinearColor(0.7f, 0.5f, 0.05f);
	TelegraphTime = 0.4f;
	AttackReach = 170.f;
	AttackHalfAngle = 60.f;
	AttackDamage = 6.f;
	AttackStartRange = 140.f;
	ChaseSpeed = 480.f;
	PatrolSpeed = 220.f;
	RecoverTime = 0.6f;
	LockOnHeightOffset = 10.f;
}

void AAnanseYoungSnake::BeginPlay()
{
	Super::BeginPlay();
	WispMesh->SetVisibility(false);
	if (UAbilitySystemComponent* ASC = GetAbilitySystemComponent())
	{
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxHealthAttribute(), 40.f);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetHealthAttribute(), 40.f);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetMaxComposureAttribute(), 40.f);
		ASC->SetNumericAttributeBase(UAnanseAttributeSet::GetComposureAttribute(), 40.f);
	}
}
