// Legend of Ananse

#include "AnanseStaffProjectile.h"
#include "AnanseArt.h"
#include "AnanseStaffComponent.h"
#include "AnanseExplosivePot.h"
#include "AbilitySystemInterface.h"
#include "CableComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SplineComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/ProjectileMovementComponent.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/ConstructorHelpers.h"

namespace
{
	constexpr float StaffLength = 160.f;
}

AAnanseStaffProjectile::AAnanseStaffProjectile()
{
	PrimaryActorTick.bCanEverTick = true;
	PrimaryActorTick.TickGroup = TG_PostPhysics;

	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));
	static ConstructorHelpers::FObjectFinder<UStaticMesh> ConeMesh(TEXT("/Engine/BasicShapes/Cone.Cone"));

	// Collision sits at the hooked tip
	Collision = CreateDefaultSubobject<USphereComponent>(TEXT("Collision"));
	Collision->InitSphereRadius(10.f);
	Collision->SetCollisionObjectType(ECC_WorldDynamic);
	Collision->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
	Collision->SetCollisionResponseToAllChannels(ECR_Block);
	Collision->SetCollisionResponseToChannel(ECC_Camera, ECR_Ignore);
	Collision->SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore);
	RootComponent = Collision;

	// Shaft trails behind the tip along -X (engine cylinder is 100 cm tall along Z)
	ShaftMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("ShaftMesh"));
	ShaftMesh->SetupAttachment(Collision);
	ShaftMesh->SetStaticMesh(CylinderMesh.Object);
	ShaftMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
	ShaftMesh->SetRelativeLocation(FVector(-StaffLength * 0.5f, 0.f, 0.f));
	ShaftMesh->SetRelativeScale3D(FVector(0.06f, 0.06f, StaffLength / 100.f));
	ShaftMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Placeholder hook: a small cone at the tip, tilted
	HookMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("HookMesh"));
	HookMesh->SetupAttachment(Collision);
	HookMesh->SetStaticMesh(ConeMesh.Object);
	HookMesh->SetRelativeRotation(FRotator(-60.f, 0.f, 0.f));
	HookMesh->SetRelativeLocation(FVector(-6.f, 0.f, 6.f));
	HookMesh->SetRelativeScale3D(FVector(0.12f, 0.12f, 0.25f));
	HookMesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ProjectileMovement = CreateDefaultSubobject<UProjectileMovementComponent>(TEXT("ProjectileMovement"));
	ProjectileMovement->UpdatedComponent = Collision;
	ProjectileMovement->bAutoActivate = false;
	ProjectileMovement->InitialSpeed = 0.f;
	ProjectileMovement->MaxSpeed = 6000.f;
	ProjectileMovement->ProjectileGravityScale = 0.15f;
	ProjectileMovement->bRotationFollowsVelocity = true;
	ProjectileMovement->bShouldBounce = false;

	// Silk line from the back of the staff to Ananse's hand
	SilkLine = CreateDefaultSubobject<UCableComponent>(TEXT("SilkLine"));
	SilkLine->SetupAttachment(Collision);
	SilkLine->SetRelativeLocation(FVector(-StaffLength, 0.f, 0.f));
	SilkLine->CableWidth = 1.2f;
	SilkLine->NumSegments = 16;
	SilkLine->NumSides = 4;
	SilkLine->SolverIterations = 3;
	SilkLine->bEnableStiffness = true;
	SilkLine->CableGravityScale = 0.25f;
	SilkLine->CableLength = 100.f;
	SilkLine->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	ReturnPath = CreateDefaultSubobject<USplineComponent>(TEXT("ReturnPath"));
	ReturnPath->SetupAttachment(Collision);
	ReturnPath->SetUsingAbsoluteLocation(true);
	ReturnPath->SetUsingAbsoluteRotation(true);
	ReturnPath->SetUsingAbsoluteScale(true);
	ReturnPath->ClearSplinePoints();

	InitialLifeSpan = 0.f;
}

void AAnanseStaffProjectile::Launch(UAnanseStaffComponent* InOwnerComponent, const FVector& Direction, float Speed)
{
	OwnerComponent = InOwnerComponent;

	if (AActor* Thrower = GetOwner())
	{
		Collision->IgnoreActorWhenMoving(Thrower, true);
	}

	// Silk colour: warm off-white
	if (UMaterialInstanceDynamic* SilkMID = AnanseArt::FlatMID(SilkLine))
	{
		SilkMID->SetVectorParameterValue(TEXT("Color"), FLinearColor(0.95f, 0.92f, 0.8f));
	}

	// The same staff as in Ananse's hand (cast v2: pivot at the grip; older: at the foot), long axis +Z:
	// laid along -X with its top at the tip; no placeholder hook
	const TArray<const AnanseArt::FHandProp*> Props = AnanseArt::HandPropsOf(TEXT("Ananse"));
	UStaticMesh* Staff = Props.Num() > 0 ? AnanseArt::LoadProp(Props[0]->Mesh) : nullptr;
	Staff = Staff ? Staff : AnanseArt::LoadProp(TEXT("SM_AnanseStaff"));
	const bool bArtStaff = Staff != nullptr;
	if (Staff)
	{
		const FBox Bounds = Staff->GetBoundingBox();
		const float Length = Bounds.GetSize().Z;
		const float Scale = StaffLength / FMath::Max(1.f, Length);
		ShaftMesh->SetStaticMesh(Staff);
		ShaftMesh->EmptyOverrideMaterials();
		ShaftMesh->SetRelativeRotation(FRotator(-90.f, 0.f, 0.f));
		ShaftMesh->SetRelativeLocation(FVector(-StaffLength - Bounds.Min.Z * Scale, 0.f, 0.f)); // foot at -StaffLength
		ShaftMesh->SetRelativeScale3D(FVector(Scale));
		HookMesh->SetVisibility(false);
	}
	for (UStaticMeshComponent* Mesh : { ShaftMesh.Get(), HookMesh.Get() })
	{
		if (bArtStaff && Mesh == ShaftMesh)
		{
			continue;
		}
		if (UMaterialInstanceDynamic* MID = AnanseArt::FlatMID(Mesh))
		{
			MID->SetVectorParameterValue(TEXT("Color"), Mesh == HookMesh ? FLinearColor(0.6f, 0.45f, 0.1f) : FLinearColor(0.25f, 0.13f, 0.05f));
		}
	}

	State = EAnanseStaffState::Flying;
	FlightTime = 0.f;
	SetActorRotation(Direction.Rotation());

	ProjectileMovement->OnProjectileStop.AddUniqueDynamic(this, &AAnanseStaffProjectile::HandleProjectileStop);
	ProjectileMovement->Velocity = Direction.GetSafeNormal() * Speed;
	ProjectileMovement->Activate(true);

	UpdateSilkLine();
}

FVector AAnanseStaffProjectile::GetHandLocation() const
{
	if (const UAnanseStaffComponent* Comp = OwnerComponent.Get())
	{
		return Comp->GetHandLocation();
	}
	return GetOwner() ? GetOwner()->GetActorLocation() : GetActorLocation();
}

void AAnanseStaffProjectile::HandleProjectileStop(const FHitResult& Hit)
{
	if (State != EAnanseStaffState::Flying)
	{
		return;
	}

	// A pot goes up and the staff comes straight back
	if (AAnanseExplosivePot* Pot = Cast<AAnanseExplosivePot>(Hit.GetActor()))
	{
		Pot->Explode(GetOwner());
		State = EAnanseStaffState::Pinned;
		ProjectileMovement->Deactivate();
		BeginRecall();
		return;
	}

	State = EAnanseStaffState::Pinned;
	ProjectileMovement->Deactivate();

	// Sink the tip a little into the surface
	const FVector Forward = GetActorForwardVector();
	SetActorLocation(Hit.ImpactPoint + Forward * PinDepth);

	AActor* HitActor = Hit.GetActor();
	PinnedActor = HitActor;

	if (USceneComponent* HitComp = Hit.GetComponent())
	{
		AttachToComponent(HitComp, FAttachmentTransformRules::KeepWorldTransform);
	}

	const bool bIsEnemy = HitActor && HitActor != GetOwner() && Cast<IAbilitySystemInterface>(HitActor) != nullptr;
	if (UAnanseStaffComponent* Comp = OwnerComponent.Get())
	{
		Comp->NotifyStaffPinned(HitActor, bIsEnemy);
	}
}

void AAnanseStaffProjectile::BeginRecall()
{
	if (State == EAnanseStaffState::Returning)
	{
		return;
	}

	DetachFromActor(FDetachmentTransformRules::KeepWorldTransform);
	ProjectileMovement->Deactivate();
	Collision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

	// Don't strike what we were stuck in as we pull out
	HitOnReturn.Reset();
	if (AActor* Pinned = PinnedActor.Get())
	{
		HitOnReturn.Add(Pinned);
	}
	PinnedActor.Reset();

	// Curved path: start -> bent midpoint -> hand. The end point follows the hand every tick
	const FVector Start = GetActorLocation();
	const FVector End = GetHandLocation();
	const FVector ToHand = End - Start;
	const float Distance = ToHand.Size();
	FVector Side = FVector::CrossProduct(ToHand.GetSafeNormal(), FVector::UpVector).GetSafeNormal();
	if (Side.IsNearlyZero())
	{
		Side = FVector::RightVector;
	}
	const FVector Mid = Start + ToHand * 0.5f + Side * Distance * ReturnCurveAmount + FVector::UpVector * Distance * ReturnCurveAmount * 0.3f;

	ReturnPath->ClearSplinePoints(false);
	ReturnPath->AddSplinePoint(Start, ESplineCoordinateSpace::World, false);
	ReturnPath->AddSplinePoint(Mid, ESplineCoordinateSpace::World, false);
	ReturnPath->AddSplinePoint(End, ESplineCoordinateSpace::World, true);

	const float ReturnSpeed = OwnerComponent.IsValid() ? OwnerComponent->ReturnSpeed : 2800.f;
	ReturnDuration = FMath::Clamp(ReturnPath->GetSplineLength() / FMath::Max(ReturnSpeed, 1.f), 0.15f, 2.f);
	ReturnElapsed = 0.f;
	State = EAnanseStaffState::Returning;
}

void AAnanseStaffProjectile::Tick(float DeltaSeconds)
{
	Super::Tick(DeltaSeconds);

	switch (State)
	{
	case EAnanseStaffState::Flying:
		FlightTime += DeltaSeconds;
		if (OwnerComponent.IsValid() && FlightTime > OwnerComponent->MaxFlightTime)
		{
			BeginRecall();
		}
		break;
	case EAnanseStaffState::Returning:
		TickReturn(DeltaSeconds);
		break;
	default:
		break;
	}

	UpdateSilkLine();
}

void AAnanseStaffProjectile::TickReturn(float DeltaSeconds)
{
	// Keep the end of the path on the moving hand
	const int32 LastPoint = ReturnPath->GetNumberOfSplinePoints() - 1;
	ReturnPath->SetLocationAtSplinePoint(LastPoint, GetHandLocation(), ESplineCoordinateSpace::World, true);

	ReturnElapsed += DeltaSeconds;
	const float Alpha = FMath::Clamp(ReturnElapsed / ReturnDuration, 0.f, 1.f);
	const float Length = ReturnPath->GetSplineLength();
	const float DistanceAlong = Length * Alpha;

	const FVector OldLocation = GetActorLocation();
	const FVector NewLocation = ReturnPath->GetLocationAtDistanceAlongSpline(DistanceAlong, ESplineCoordinateSpace::World);
	const FVector Tangent = ReturnPath->GetTangentAtDistanceAlongSpline(DistanceAlong, ESplineCoordinateSpace::World);

	// Strike enemies along the way
	if (UWorld* World = GetWorld())
	{
		TArray<FHitResult> Hits;
		FCollisionQueryParams Params(SCENE_QUERY_STAT(AnanseStaffReturn), false, this);
		Params.AddIgnoredActor(GetOwner());
		FCollisionObjectQueryParams ObjectParams(ECC_Pawn);
		World->SweepMultiByObjectType(Hits, OldLocation, NewLocation, FQuat::Identity, ObjectParams, FCollisionShape::MakeSphere(ReturnHitRadius), Params);
		for (const FHitResult& Hit : Hits)
		{
			AActor* HitActor = Hit.GetActor();
			if (HitActor && !HitOnReturn.Contains(HitActor) && Cast<IAbilitySystemInterface>(HitActor))
			{
				HitOnReturn.Add(HitActor);
				if (UAnanseStaffComponent* Comp = OwnerComponent.Get())
				{
					Comp->NotifyStaffHitOnReturn(HitActor);
				}
			}
		}
	}

	// Fly hook-first back towards the hand
	SetActorLocationAndRotation(NewLocation, (Tangent.IsNearlyZero() ? GetActorForwardVector() : Tangent.GetSafeNormal()).Rotation());

	if (Alpha >= 1.f)
	{
		if (UAnanseStaffComponent* Comp = OwnerComponent.Get())
		{
			Comp->NotifyStaffCaught(this);
		}
		Destroy();
	}
}

void AAnanseStaffProjectile::UpdateSilkLine()
{
	const UAnanseStaffComponent* Comp = OwnerComponent.Get();
	const AActor* Thrower = GetOwner();
	if (!Comp || !Thrower)
	{
		SilkLine->SetVisibility(false);
		return;
	}

	// Cable end is relative to its attach-end actor's root; we drive it in world space via the owner
	USceneComponent* ThrowerRoot = Thrower->GetRootComponent();
	SilkLine->SetAttachEndToComponent(ThrowerRoot);
	SilkLine->EndLocation = ThrowerRoot->GetComponentTransform().InverseTransformPosition(Comp->GetHandLocation());

	// Keep the line nearly taut
	const float Span = FVector::Dist(SilkLine->GetComponentLocation(), Comp->GetHandLocation());
	SilkLine->CableLength = FMath::Max(Span * 0.98f, 10.f);
	SilkLine->SetVisibility(true);
}
