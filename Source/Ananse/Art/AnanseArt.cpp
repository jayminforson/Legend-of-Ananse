// Legend of Ananse

#include "AnanseArt.h"
#include "Ananse.h"
#include "Animation/AnimInstance.h"
#include "Animation/AnimSequence.h"
#include "Components/CapsuleComponent.h"
#include "Components/MeshComponent.h"
#include "Components/SkeletalMeshComponent.h"
#include "Engine/SkeletalMesh.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "GameFramework/Character.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "HAL/IConsoleManager.h"

namespace AnanseArt
{
	const TCHAR* const Ananse = TEXT("/Game/Ananse/Art/Characters/Ananse/SKM_Ananse.SKM_Ananse");
	const TCHAR* const HungryGhost = TEXT("/Game/Ananse/Art/Characters/HungryGhost/SKM_HungryGhost.SKM_HungryGhost");
	const TCHAR* const GraveKeeper = TEXT("/Game/Ananse/Art/Characters/GraveKeeper/SKM_GraveKeeper.SKM_GraveKeeper");
	const TCHAR* const OwuoHerald = TEXT("/Game/Ananse/Art/Characters/OwuoHerald/SKM_OwuoHerald.SKM_OwuoHerald");
	const TCHAR* const OwuoHunter = TEXT("/Game/Ananse/Art/Characters/OwuoHunter/SKM_OwuoHunter.SKM_OwuoHunter");
	const TCHAR* const Ntikuma = TEXT("/Game/Ananse/Art/Characters/Ntikuma/SKM_Ntikuma.SKM_Ntikuma");
	const TCHAR* const Onini = TEXT("/Game/Ananse/Art/Characters/Onini/SKM_Onini.SKM_Onini");
	const TCHAR* const OkonoreYaa = TEXT("/Game/Ananse/Art/Characters/OkonoreYaa/SKM_OkonoreYaa.SKM_OkonoreYaa");
	const TCHAR* const YaNsia = TEXT("/Game/Ananse/Art/Characters/YaNsia/SKM_YaNsia.SKM_YaNsia");
	const TCHAR* const Owuo = TEXT("/Game/Ananse/Art/Characters/Owuo/SKM_Owuo.SKM_Owuo");

	static TAutoConsoleVariable<FString> CVarAnanseMesh(TEXT("Ananse.Mesh"), TEXT("/Game/Ananse/Art/Characters/Ananse/SKM_Ananse.SKM_Ananse"),
		TEXT("Ananse's body (skeletal mesh path on SK_Mannequin): the painting-based SKM_Ananse, or a MetaHuman export. Takes effect on the next level load."));

	FString AnanseMeshPath()
	{
		return CVarAnanseMesh.GetValueOnGameThread();
	}
	const TCHAR* const OniniBrood = TEXT("/Game/Ananse/Art/Characters/OniniBrood/SKM_OniniBrood.SKM_OniniBrood");
	const TCHAR* const RiverSpirit = TEXT("/Game/Ananse/Art/Characters/RiverSpirit/SKM_RiverSpirit.SKM_RiverSpirit");

	static const TCHAR* const AnimClassPath = TEXT("/Game/Characters/Mannequins/Anims/Unarmed/ABP_Unarmed.ABP_Unarmed_C");
	static const TCHAR* const RimPath = TEXT("/Game/Ananse/Materials/M_AnanseRim.M_AnanseRim");
	static const TCHAR* const HairCardPath = TEXT("/Game/Ananse/Materials/M_AnanseHairCard.M_AnanseHairCard");

	UObject* LoadIfPresent(const TCHAR* ObjectPath)
	{
		const FSoftObjectPath Path(ObjectPath);
		if (!FPackageName::DoesPackageExist(Path.GetLongPackageName()))
		{
			return nullptr;
		}
		return Path.TryLoad();
	}

	UMaterialInstanceDynamic* FlatMID(UMeshComponent* Component, int32 Slot)
	{
		if (!Component)
		{
			return nullptr;
		}
		static TWeakObjectPtr<UMaterialInterface> Flat;
		if (!Flat.IsValid())
		{
			Flat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/Ananse/Materials/M_AnanseFlat.M_AnanseFlat"));
			if (!Flat.IsValid())
			{
				Flat = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
			}
		}
		if (Flat.IsValid())
		{
			Component->SetMaterial(Slot, Flat.Get());
		}
		return Component->CreateAndSetMaterialInstanceDynamic(Slot);
	}

	UStaticMesh* LoadProp(const TCHAR* Name)
	{
		const FString Path = FString::Printf(TEXT("/Game/Ananse/Art/Props/%s.%s"), Name, Name);
		return Cast<UStaticMesh>(LoadIfPresent(*Path));
	}

	/** Texture for a brow/lash/hair slot: same folder, "Human_" dropped; shared MakeHuman cards as a fallback */
	static UTexture2D* FindCardTexture(const USkeletalMesh* Mesh, const FString& SlotName)
	{
		const FString Folder = FPackageName::GetLongPackagePath(Mesh->GetOutermost()->GetName());
		FString Base = SlotName;
		Base.RemoveFromStart(TEXT("Human_"));
		TArray<FString> Candidates = { Folder / Base + TEXT(".") + Base, Folder / Base + TEXT("_diffuse.") + Base + TEXT("_diffuse") };
		const FString Lower = SlotName.ToLower();
		if (Lower.Contains(TEXT("brow")))
		{
			Candidates.Add(TEXT("/Game/Ananse/Art/Characters/HungryGhost/eyebrow010.eyebrow010"));
		}
		else if (Lower.Contains(TEXT("lash")))
		{
			Candidates.Add(TEXT("/Game/Ananse/Art/Characters/HungryGhost/eyelashes02.eyelashes02"));
		}
		for (const FString& C : Candidates)
		{
			if (UTexture2D* Tex = Cast<UTexture2D>(LoadIfPresent(*C)))
			{
				return Tex;
			}
		}
		return nullptr;
	}

	/** Imported eyebrow/eyelash/hair cards came in opaque (dark patches): give them a masked card material */
	static void FixHairCards(USkeletalMeshComponent* MeshComp)
	{
		const USkeletalMesh* Mesh = MeshComp->GetSkeletalMeshAsset();
		UMaterialInterface* Card = Cast<UMaterialInterface>(LoadIfPresent(HairCardPath));
		if (!Mesh || !Card)
		{
			return;
		}
		const TArray<FSkeletalMaterial>& Slots = Mesh->GetMaterials();
		for (int32 i = 0; i < Slots.Num(); ++i)
		{
			const FString Name = Slots[i].MaterialSlotName.ToString();
			const FString Lower = Name.ToLower();
			const bool bHair = Lower.Contains(TEXT("short")) || Lower.Contains(TEXT("hair"));
			if (!Lower.Contains(TEXT("brow")) && !Lower.Contains(TEXT("lash")) && !bHair)
			{
				continue;
			}
			UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Card, MeshComp);
			if (UTexture2D* Tex = FindCardTexture(Mesh, Name))
			{
				MID->SetTextureParameterValue(TEXT("Tex"), Tex);
			}
			MID->SetVectorParameterValue(TEXT("Tint"), bHair ? FLinearColor(0.025f, 0.02f, 0.018f) : FLinearColor(0.04f, 0.03f, 0.025f));
			MeshComp->SetMaterial(i, MID);
		}
	}

	bool ApplyCharacterMesh(ACharacter* Character, const TCHAR* MeshPath, float Scale)
	{
		USkeletalMeshComponent* MeshComp = Character ? Character->GetMesh() : nullptr;
		USkeletalMesh* Mesh = Cast<USkeletalMesh>(LoadIfPresent(MeshPath));
		if (!MeshComp || !Mesh)
		{
			return false;
		}
		MeshComp->SetSkeletalMeshAsset(Mesh);
		MeshComp->EmptyOverrideMaterials();
		const float HalfHeight = Character->GetCapsuleComponent()->GetUnscaledCapsuleHalfHeight();
		MeshComp->SetRelativeLocationAndRotation(FVector(0.f, 0.f, -HalfHeight), FRotator(0.f, -90.f, 0.f));
		// The mesh is attached to the capsule, which some enemies scale up or down
		const float CapsuleScale = FMath::Max(KINDA_SMALL_NUMBER, Character->GetCapsuleComponent()->GetRelativeScale3D().Z);
		MeshComp->SetRelativeScale3D(FVector(Scale / CapsuleScale));
		MeshComp->SetVisibility(true);
		MeshComp->SetHiddenInGame(false);
		MeshComp->VisibilityBasedAnimTickOption = EVisibilityBasedAnimTickOption::OnlyTickPoseWhenRendered;
		if (UClass* AnimClass = Cast<UClass>(LoadIfPresent(AnimClassPath)))
		{
			MeshComp->SetAnimInstanceClass(AnimClass);
		}
		FixHairCards(MeshComp);
		UE_LOG(LogAnanse, Log, TEXT("%s: art mesh %s at scale %.3f"), *Character->GetName(), *Mesh->GetName(), Scale);
		return true;
	}

	bool ApplySkeletalMesh(USkeletalMeshComponent* MeshComp, const TCHAR* MeshPath, float Scale)
	{
		USkeletalMesh* Mesh = MeshComp ? Cast<USkeletalMesh>(LoadIfPresent(MeshPath)) : nullptr;
		if (!Mesh)
		{
			return false;
		}
		MeshComp->SetSkeletalMeshAsset(Mesh);
		MeshComp->EmptyOverrideMaterials();
		MeshComp->SetRelativeScale3D(FVector(Scale));
		if (UClass* AnimClass = Cast<UClass>(LoadIfPresent(AnimClassPath)))
		{
			MeshComp->SetAnimInstanceClass(AnimClass);
		}
		FixHairCards(MeshComp);
		return true;
	}

	UMaterialInstanceDynamic* AddRimOverlay(ACharacter* Character, const FLinearColor& Color, float Strength)
	{
		USkeletalMeshComponent* MeshComp = Character ? Character->GetMesh() : nullptr;
		UMaterialInterface* Rim = Cast<UMaterialInterface>(LoadIfPresent(RimPath));
		if (!MeshComp || !Rim)
		{
			return nullptr;
		}
		UMaterialInstanceDynamic* MID = UMaterialInstanceDynamic::Create(Rim, MeshComp);
		MID->SetVectorParameterValue(TEXT("Color"), Color);
		MID->SetScalarParameterValue(TEXT("Strength"), Strength);
		MeshComp->SetOverlayMaterial(MID);
		return MID;
	}

	void PlayAttack(ACharacter* Character, int32 Which, float Duration)
	{
		static const TCHAR* const Clips[] = {
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"),
		};
		USkeletalMeshComponent* MeshComp = Character ? Character->GetMesh() : nullptr;
		UAnimInstance* Anim = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
		UAnimSequence* Seq = Anim ? Cast<UAnimSequence>(LoadIfPresent(Clips[FMath::Clamp(Which, 0, 3)])) : nullptr;
		if (!Seq)
		{
			return;
		}
		const float Rate = Duration > 0.05f ? FMath::Clamp(Seq->GetPlayLength() / Duration, 0.3f, 3.f) : 1.f;
		Anim->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), 0.08f, 0.2f, Rate);
	}

	void StopAttack(ACharacter* Character, float BlendOut)
	{
		USkeletalMeshComponent* MeshComp = Character ? Character->GetMesh() : nullptr;
		if (UAnimInstance* Anim = MeshComp ? MeshComp->GetAnimInstance() : nullptr)
		{
			Anim->StopSlotAnimation(BlendOut, TEXT("DefaultSlot"));
		}
	}
}
