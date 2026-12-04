// Legend of Ananse

#include "AnansePlayerCharacter.h"
#include "Ananse.h"
#include "Animation/AnimInstance.h"
#include "Components/CapsuleComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Misc/PackageName.h"
#include "UObject/ConstructorHelpers.h"

AAnansePlayerCharacter::AAnansePlayerCharacter()
{
	static ConstructorHelpers::FObjectFinder<UStaticMesh> CylinderMesh(TEXT("/Engine/BasicShapes/Cylinder.Cylinder"));

	// Placeholder: a 180 cm tall, 60 cm wide post filling the capsule
	PlaceholderBody = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("PlaceholderBody"));
	PlaceholderBody->SetupAttachment(GetCapsuleComponent());
	PlaceholderBody->SetStaticMesh(CylinderMesh.Object);
	PlaceholderBody->SetRelativeScale3D(FVector(0.6f, 0.6f, 1.8f));
	PlaceholderBody->SetCollisionEnabled(ECollisionEnabled::NoCollision);
	PlaceholderBody->SetHiddenInGame(true);
	PlaceholderBody->SetVisibility(false);

	// Mannequin placement, as in the template character Blueprint
	GetMesh()->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -96.f), FRotator(0.f, -90.f, 0.f));

	// Template mannequin, used only if this copy of the project has it
	OptionalMesh = TSoftObjectPtr<USkeletalMesh>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Meshes/SKM_Manny_Simple.SKM_Manny_Simple")));
	OptionalAnimClass = TSoftClassPtr<UAnimInstance>(FSoftObjectPath(TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C")));
}

void AAnansePlayerCharacter::PostInitializeComponents()
{
	Super::PostInitializeComponents();
	ResolveAppearance();
}

bool AAnansePlayerCharacter::IsUsingPlaceholderBody() const
{
	return PlaceholderBody && PlaceholderBody->IsVisible();
}

void AAnansePlayerCharacter::ResolveAppearance()
{
	USkeletalMeshComponent* MeshComp = GetMesh();
	if (!MeshComp)
	{
		return;
	}

	if (!MeshComp->GetSkeletalMeshAsset() && !OptionalMesh.IsNull())
	{
		// Check the package exists first so a missing template asset is not an error
		if (FPackageName::DoesPackageExist(OptionalMesh.ToSoftObjectPath().GetLongPackageName()))
		{
			if (USkeletalMesh* Mesh = OptionalMesh.LoadSynchronous())
			{
				MeshComp->SetSkeletalMeshAsset(Mesh);

				if (!OptionalAnimClass.IsNull() && FPackageName::DoesPackageExist(OptionalAnimClass.ToSoftObjectPath().GetLongPackageName()))
				{
					if (UClass* AnimClass = OptionalAnimClass.LoadSynchronous())
					{
						MeshComp->SetAnimInstanceClass(AnimClass);
					}
				}
			}
		}
	}

	const bool bHasMesh = MeshComp->GetSkeletalMeshAsset() != nullptr;
	PlaceholderBody->SetHiddenInGame(bHasMesh);
	PlaceholderBody->SetVisibility(!bHasMesh);

	if (!bHasMesh)
	{
		UE_LOG(LogAnanse, Log, TEXT("%s: mannequin not found, using placeholder body"), *GetName());
	}
}
