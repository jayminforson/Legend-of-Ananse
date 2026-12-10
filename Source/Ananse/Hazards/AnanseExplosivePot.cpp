// Legend of Ananse

#include "AnanseExplosivePot.h"
#include "AnansePropPhysics.h"
#include "AnanseNoise.h"
#include "AnanseArt.h"
#include "AnanseCharacter.h"
#include "AnanseComposureTuning.h"
#include "AnanseEnemyBase.h"
#include "AnanseGameplayEffects.h"
#include "AnanseGameplayTags.h"
#include "Ananse.h"
#include "AnanseFeedback.h"
#include "Kismet/GameplayStatics.h"
#include "AbilitySystemComponent.h"
#include "AbilitySystemGlobals.h"
#include "Components/SphereComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "TimerManager.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float BlastDuration = 0.35f;
}

AAnanseExplosivePot::AAnanseExplosivePot()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.bStartWithTickEnabled = false;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> SphereMesh(TEXT("/Engine/BasicShapes/Sphere.Sphere"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(45.f);
	Collision->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
	RootComponent = Collision;

	Trigger = CreateDefaultSubobject<USphereComponent>(TEXT("Trigger"));
	Trigger->SetupAttachment(Collision);
	Trigger->InitSphereRadius(120.f);
	Trigger->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Trigger->SetCollisionResponseToAllChannels(ECR_Ignore);
	Trigger->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
	Trigger->SetGenerateOverlapEvents(true);

	PotMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PotMesh"));
	PotMesh->SetupAttachment(Collision);
	PotMesh->SetStaticMesh(SphereMesh.Object);
	PotMesh->SetRelativeScale3D(FVector(0.9f, 0.9f, 0.8f));
	PotMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	LidMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("LidMesh"));
	LidMesh->SetupAttachment(Collision);
	LidMesh->SetStaticMesh(CylinderMesh.Object);
	LidMesh->SetRelativeLocation(FVector(0.f, 0.f, 38.f));
	LidMesh->SetRelativeScale3D(FVector(0.45f, 0.45f, 0.12f));
	LidMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	BlastMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("BlastMesh"));
	BlastMesh->SetupAttachment(Collision);
	BlastMesh->SetStaticMesh(SphereMesh.Object);
	BlastMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	BlastMesh->SetCastShadow(false);
	BlastMesh->SetHiddenInGame(true);
}

void AAnanseExplosivePot::BeginPlay()
{
	Super::BeginPlay();
	Trigger->OnComponentBeginOverlap.AddDynamic(this, &AAnanseExplosivePot::HandleTriggerOverlap);

	if (UMaterialInstanceDynamic* PotMID = AnanseArt::FlatMID(PotMesh))
	{
		PotMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.55f, 0.22f, 0.06f));
	}
	if (UMaterialInstanceDynamic* LidMID = AnanseArt::FlatMID(LidMesh))
	{
		LidMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.9f, 0.35f, 0.02f));
	}
	BlastMaterial = AnanseArt::FlatMID(BlastMesh);
	if (BlastMaterial)
	{
		BlastMaterial->SetVectorParameterValue(TEXT("Color"), FLinearColor(1.f, 0.55f, 0.05f));
	}
}

FVector AAnanseExplosivePot::GetLockOnLocation_Implementation() const
{
	return GetActorLocation();
}

float AAnanseExplosivePot::GetTwistHazardDistance(const FVector& Location) const
{
	return FMath::Max(0.f, FVector::Dist(Location, GetActorLocation()) - Collision->GetScaledSphereRadius());
}

void AAnanseExplosivePot::HandleTriggerOverlap(UPrimitiveComponent* OverlappedComp, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult)
{
	// A thrown or flung enemy landing on the pot sets it off
	if (const AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(OtherActor))
	{
		if (Enemy->IsBeingThrown())
		{
			Explode(OtherActor);
		}
	}
}

void AAnanseExplosivePot::Explode(AActor* SetOffBy)
{
	AnanseNoise::Report(this, GetActorLocation(), 2500.f);
	if (bExploded)
	{
		return;
	}
	bExploded = true;

	const FVector Center = GetActorLocation();
	const UAnanseComposureTuning& Tuning = UAnanseComposureTuning::Get(this);
	UAbilitySystemComponent* SourceASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(SetOffBy);

	// Damage and knock back everything in the blast
	TArray<FOverlapResult> Overlaps;
	FCollisionQueryParams Params(SCENE_QUERY_STAT(AnansePotBlast), false, this);
	GetWorld()->OverlapMultiByObjectType(Overlaps, Center, FQuat::Identity, FCollisionObjectQueryParams(ECC_Pawn), FCollisionShape::MakeSphere(BlastRadius), Params);

	TSet<AActor*> Done;
	for (const FOverlapResult& Overlap : Overlaps)
	{
		AActor* Actor = Overlap.GetActor();
		if (!Actor || Done.Contains(Actor))
		{
			continue;
		}
		Done.Add(Actor);
		UAbilitySystemComponent* TargetASC = UAbilitySystemGlobals::GetAbilitySystemComponentFromActor(Actor);

		if (AAnanseEnemyBase* Enemy = Cast<AAnanseEnemyBase>(Actor))
		{
			if (Enemy->IsDefeated() || Enemy->IsHeldAsShield())
			{
				continue;
			}
			AnanseEffects::ApplyHealthDamage(SourceASC, TargetASC, Tuning.PotBlastHealthEnemy);
			AnanseEffects::ApplyComposureDamage(SourceASC, TargetASC, Tuning.PotBlastComposure);
		}
		else if (AAnanseCharacter* Ananse = Cast<AAnanseCharacter>(Actor))
		{
			const bool bProtected = Ananse->IsGodMode() || (TargetASC && TargetASC->HasMatchingGameplayTag(AnanseGameplayTags::State_Invulnerable));
			if (!bProtected)
			{
				AnanseEffects::ApplyHealthDamage(SourceASC, TargetASC, Tuning.PotBlastHealthAnanse);
			}
		}

		if (ACharacter* Character = Cast<ACharacter>(Actor))
		{
			FVector Away = Character->GetActorLocation() - Center;
			Away.Z = 0.f;
			Character->LaunchCharacter(Away.GetSafeNormal() * KnockbackSpeed + FVector(0.f, 0.f, 350.f), true, true);
		}
	}

	// Chain reaction
	for (TActorIterator<AAnanseExplosivePot> It(GetWorld()); It; ++It)
	{
		AAnanseExplosivePot* Other = *It;
		if (Other != this && !Other->HasExploded() && FVector::Dist(Other->GetActorLocation(), Center) <= BlastRadius)
		{
			FTimerHandle ChainHandle;
			GetWorldTimerManager().SetTimer(ChainHandle, FTimerDelegate::CreateWeakLambda(Other, [Other, SetOffBy]() { Other->Explode(SetOffBy); }), 0.15f, false);
		}
	}

	// Sound and a camera shake that fades with distance
	AnanseFeedback::PlaySfx(this, AnanseFeedback::ESfx::Explosion);
	if (AAnanseCharacter* Player = Cast<AAnanseCharacter>(UGameplayStatics::GetPlayerCharacter(this, 0)))
	{
		const float Dist = FVector::Dist(Player->GetActorLocation(), Center);
		Player->AddCameraShake(FMath::GetMappedRangeValueClamped(FVector2D(300.f, 2500.f), FVector2D(18.f, 0.f), Dist));
	}

	// The pot shatters into shards that tumble and settle; loose props nearby are thrown about
	if (UAnansePropPhysics* Props = UAnansePropPhysics::Get(this))
	{
		Props->Shatter(Center, PotMesh->GetMaterial(0), 10, 700.f, FMath::Max(0.6f, PotMesh->Bounds.BoxExtent.GetMax() / 45.f));
		Props->Blast(Center, BlastRadius * 1.2f);
	}

	// Hide the pot, show the blast
	PotMesh->SetHiddenInGame(true);
	LidMesh->SetHiddenInGame(true);
	SetActorEnableCollision(false);
	BlastMesh->SetHiddenInGame(false);
	BlastAge = 0.f;
	SetActorTickEnabled(true);

	UE_LOG(LogAnanse, Log, TEXT("%s exploded (set off by %s), caught %d"), *GetName(), *GetNameSafe(SetOffBy), Done.Num());
	OnExploded.Broadcast(this, SetOffBy);

	if (RespawnTime > 0.f)
	{
		GetWorldTimerManager().SetTimer(RespawnTimer, this, &AAnanseExplosivePot::Respawn, RespawnTime, false);
	}
}

void AAnanseExplosivePot::Respawn()
{
	GetWorldTimerManager().ClearTimer(RespawnTimer);
	bExploded = false;
	PotMesh->SetHiddenInGame(false);
	LidMesh->SetHiddenInGame(false);
	BlastMesh->SetHiddenInGame(true);
	SetActorEnableCollision(true);
	UE_LOG(LogAnanse, Log, TEXT("%s respawned"), *GetName());
}

void AAnanseExplosivePot::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);
	if (BlastAge < 0.f)
	{
		SetActorTickEnabled(false);
		return;
	}
	BlastAge += DeltaSeconds;
	const float Alpha = FMath::Clamp(BlastAge / BlastDuration, 0.f, 1.f);
	// Engine sphere is 100 cm across: grow to the blast diameter
	BlastMesh->SetRelativeScale3D(FVector(FMath::Lerp(0.5f, BlastRadius * 2.f / 100.f, FMath::Sqrt(Alpha))));
	if (BlastMaterial)
	{
		BlastMaterial->SetVectorParameterValue(TEXT("Color"), FMath::Lerp(FLinearColor(1.f, 0.85f, 0.3f), FLinearColor(0.35f, 0.08f, 0.02f), Alpha));
	}
	if (Alpha >= 1.f)
	{
		BlastMesh->SetHiddenInGame(true);
		BlastAge = -1.f;
		SetActorTickEnabled(false);
	}
}
