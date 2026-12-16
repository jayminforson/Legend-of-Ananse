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
#include "Components/StaticMeshComponent.h"
#include "Misc/Paths.h"
#include "UObject/UObjectIterator.h"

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
		const FString Path = FString::Printf(TEXT("/Game/Ananse/Art/Props/%s.%s"), Name, *FPaths::GetCleanFilename(Name));
		return Cast<UStaticMesh>(LoadIfPresent(*Path));
	}

	TArray<FHandProp>& HandProps()
	{
		// Manny's hand_r X axis runs up the forearm, hand_l's (mirrored) down it: a prop's long part (-Z below the grip)
	// hangs down with pitch -90 in the right hand and +90 in the left
	static TArray<FHandProp> Props = {
			{ TEXT("Ananse"),      TEXT("Ananse/SM_Ananse_Staff"),              TEXT("hand_r"),   FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f) },
			{ TEXT("GraveKeeper"), TEXT("GraveKeeper/SM_GraveKeeper_Scythe"),   TEXT("hand_r"),   FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f) },
			{ TEXT("GraveKeeper"), TEXT("GraveKeeper/SM_GraveKeeper_Lantern"),  TEXT("hand_l"),   FVector::ZeroVector, FRotator(90.f, 0.f, 0.f) },
			{ TEXT("OwuoHunter"),  TEXT("OwuoHunter/SM_OwuoHunter_Blade"),      TEXT("hand_r"),   FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f) },
			{ TEXT("OwuoHerald"),  TEXT("OwuoHerald/SM_OwuoHerald_Drum"),       TEXT("hand_l"),   FVector::ZeroVector, FRotator(90.f, 0.f, 0.f) },
			{ TEXT("OwuoHerald"),  TEXT("OwuoHerald/SM_OwuoHerald_Rattle"),     TEXT("hand_r"),   FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f) },
			{ TEXT("Owuo"),        TEXT("Owuo/SM_Owuo_Ladder"),                 TEXT("spine_05"), FVector(0.f, -25.f, 0.f), FRotator(-90.f, 0.f, 0.f) }, // on the back
			{ TEXT("YaNsia"),      TEXT("YaNsia/SM_YaNsia_WalkingStick"),       TEXT("hand_r"),   FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f) },
			{ TEXT("OkonoreYaa"),  TEXT("OkonoreYaa/SM_OkonoreYaa_Shuttle"),    TEXT("hand_r"),   FVector::ZeroVector, FRotator(-90.f, 0.f, 0.f) },
			{ TEXT("HungryGhost"), TEXT("HungryGhost/SM_HungryGhost_Bowl"),     TEXT("hand_l"),   FVector::ZeroVector, FRotator(90.f, 0.f, 0.f) },
			// Onini's snake skeleton has no hands: his arms ride the chest bone, so the spear does too, placed at his
			// modelled right hand and standing upright (mesh space)
			{ TEXT("Onini"),       TEXT("Onini/SM_Onini_Spear"),                TEXT("spine_04"), FVector(-138.f, 64.f, 247.f), FRotator::ZeroRotator, true },
		};
		return Props;
	}

	TArray<const FHandProp*> HandPropsOf(const TCHAR* Owner)
	{
		TArray<const FHandProp*> Out;
		for (const FHandProp& P : HandProps())
		{
			if (FCString::Stricmp(P.Owner, Owner) == 0) { Out.Add(&P); }
		}
		return Out;
	}

	UStaticMeshComponent* AttachHandProp(USkeletalMeshComponent* Body, const FHandProp& Prop, UStaticMeshComponent* Reuse)
	{
		UStaticMesh* Mesh = Body ? LoadProp(Prop.Mesh) : nullptr;
		if (!Mesh)
		{
			return nullptr;
		}
		const FName Socket = Body->DoesSocketExist(Prop.Socket) ? FName(Prop.Socket) : FName(TEXT("hand_r"));
		if (!Body->DoesSocketExist(Socket))
		{
			UE_LOG(LogAnanse, Warning, TEXT("%s has neither %s nor hand_r for %s"), *GetNameSafe(Body->GetOwner()), Prop.Socket, Prop.Mesh);
			return nullptr;
		}
		UStaticMeshComponent* Comp = Reuse;
		if (!Comp)
		{
			Comp = NewObject<UStaticMeshComponent>(Body->GetOwner(), *FString::Printf(TEXT("Prop_%s"), *FPaths::GetCleanFilename(Prop.Mesh)));
			Comp->SetCollisionEnabled(ECollisionEnabled::NoCollision);
			Comp->SetCastShadow(true);
			Comp->RegisterComponent();
		}
		Comp->SetStaticMesh(Mesh);
		Comp->EmptyOverrideMaterials();
		Comp->AttachToComponent(Body, FAttachmentTransformRules::KeepRelativeTransform, Socket);
		// The bone at the reference pose, in the mesh's space (its scale too: some imported skeletons carry one)
		FTransform BoneCS = FTransform::Identity;
		if (const USkeletalMesh* Skel = Body->GetSkeletalMeshAsset())
		{
			const FReferenceSkeleton& Ref = Skel->GetRefSkeleton();
			for (int32 Bone = Ref.FindBoneIndex(Socket); Bone != INDEX_NONE; Bone = Ref.GetParentIndex(Bone))
			{
				BoneCS = BoneCS * Ref.GetRefBonePose()[Bone];
			}
		}
		// Props are modelled at world scale: undo the character's mesh (and bone) scale so a big Owuo doesn't get a giant ladder
		const FVector BodyScale = Body->GetComponentScale() * BoneCS.GetScale3D();
		Comp->SetRelativeLocationAndRotation(Prop.Offset, Prop.Rotation);
		if (Prop.bMeshSpace)
		{
			// Mesh-space placement -> relative to the bone at the reference pose
			const FTransform Rel = FTransform(Prop.Rotation, Prop.Offset).GetRelativeTransform(BoneCS);
			Comp->SetRelativeLocationAndRotation(Rel.GetLocation(), Rel.GetRotation());
		}
		Comp->SetRelativeScale3D(FVector(1.f / FMath::Max(0.01, BodyScale.X), 1.f / FMath::Max(0.01, BodyScale.Y), 1.f / FMath::Max(0.01, BodyScale.Z)));
		UE_LOG(LogAnanse, Log, TEXT("%s carries %s on %s (bone scale %s, mesh %s cm, pivot-relative box %s - %s)"), *GetNameSafe(Body->GetOwner()), Prop.Mesh, *Socket.ToString(), *BoneCS.GetScale3D().ToCompactString(), *Mesh->GetBoundingBox().GetSize().ToCompactString(), *Mesh->GetBoundingBox().Min.ToCompactString(), *Mesh->GetBoundingBox().Max.ToCompactString());
		return Comp;
	}

	TArray<UStaticMeshComponent*> AttachHandProps(USkeletalMeshComponent* Body, const TCHAR* Owner, const TCHAR* Skip)
	{
		TArray<UStaticMeshComponent*> Out;
		for (const FHandProp* P : HandPropsOf(Owner))
		{
			if (Skip && FCString::Strstr(P->Mesh, Skip)) { continue; }
			if (UStaticMeshComponent* C = AttachHandProp(Body, *P)) { Out.Add(C); }
		}
		return Out;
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

	static bool PlaySequence(ACharacter* Character, UAnimSequence* Seq, float Duration, int32 Loops, float BlendIn, float BlendOut)
	{
		USkeletalMeshComponent* MeshComp = Character ? Character->GetMesh() : nullptr;
		UAnimInstance* Anim = MeshComp ? MeshComp->GetAnimInstance() : nullptr;
		const USkeletalMesh* Mesh = MeshComp ? MeshComp->GetSkeletalMeshAsset() : nullptr;
		if (!Seq || !Anim || !Mesh || Mesh->GetSkeleton() != Seq->GetSkeleton())
		{
			return false;
		}
		// Fitting a 1-1.8 s clip into a 0.45 s hit used to play it up to 3x: arms snapped unnaturally fast. Short hits now
		// skip the slow anticipation at the start (up to a fifth of the clip) and play at most 1.8x; the follow-through
		// just runs on and blends out
		const float Length = Seq->GetPlayLength();
		float Start = 0.f, Rate = 1.f;
		if (Duration > 0.05f)
		{
			Rate = Length / Duration;
			if (Rate > 1.8f)
			{
				Start = FMath::Min(0.2f * Length, Length - 1.8f * Duration);
				Rate = FMath::Clamp((Length - Start) / Duration, 0.3f, 1.8f);
			}
			Rate = FMath::Clamp(Rate, 0.3f, 1.8f);
		}
		return Anim->PlaySlotAnimationAsDynamicMontage(Seq, TEXT("DefaultSlot"), BlendIn, BlendOut, Rate, Loops, -1.f, Start) != nullptr;
	}

	UAnimSequence* MoveClip(EMove Move)
	{
		static const TCHAR* const Names[] = {
			TEXT("StandingMeleeAttackHorizontal"), TEXT("StandingMeleeAttackBackhand"), TEXT("StandingMeleeAttackDownward"),
			TEXT("ZombieAttack"), TEXT("MutantSwiping"), TEXT("MutantPunch"),
			TEXT("StandingDodgeBackward"), TEXT("StandingDodgeLeft"), TEXT("StandingDodgeRight"), TEXT("QuickRollToRun"),
			TEXT("Throw"), TEXT("ReceiverCatch"),
			TEXT("HitReaction"), TEXT("HeadHit"), TEXT("BigSideHit"), TEXT("BigSideHitMirrored"), TEXT("BigKidneyHit"),
			TEXT("KnockedDown"), TEXT("GettingUp"), TEXT("Stunned"),
			TEXT("StandingMeleeComboAttackVer1"), TEXT("GreatSwordSlash"), TEXT("StandingMeleeAttack360High"),
			TEXT("StandingMeleeComboAttackVer2"), TEXT("GreatSwordHighSpinAttack"), TEXT("Uppercut"),
			TEXT("StandingMeleeRunJumpAttack"), TEXT("GreatSwordJumpAttack"), TEXT("SwordAndShieldKick"),
		};
		static_assert(UE_ARRAY_COUNT(Names) == (int32)EMove::Num, "one clip per move");
		const int32 Index = (int32)Move;
		if (Index < 0 || Index >= (int32)EMove::Num)
		{
			return nullptr;
		}
		const FString Path = FString::Printf(TEXT("/Game/ThirdParty/Mixamo/Manny/MX_%s.MX_%s"), Names[Index], Names[Index]);
		return Cast<UAnimSequence>(LoadIfPresent(*Path));
	}

	bool PlayMove(ACharacter* Character, EMove Move, float Duration, int32 Loops, float BlendIn, float BlendOut)
	{
		return PlaySequence(Character, MoveClip(Move), Duration, Loops, BlendIn, BlendOut);
	}

	bool PlayHitReaction(ACharacter* Character, const FVector& From, bool bHeavy)
	{
		if (!Character)
		{
			return false;
		}
		FVector To = From - Character->GetActorLocation();
		To.Z = 0.f;
		const FVector Local = Character->GetActorRotation().UnrotateVector(To.GetSafeNormal());
		EMove Move = bHeavy ? EMove::HitHead : EMove::HitFront;
		if (Local.X < -0.5f) { Move = EMove::HitBack; }
		else if (Local.Y > 0.6f) { Move = EMove::HitRight; }
		else if (Local.Y < -0.6f) { Move = EMove::HitLeft; }
		return PlayMove(Character, Move, 0.f, 1, 0.05f, 0.25f);
	}

	void PlayAttack(ACharacter* Character, int32 Which, float Duration)
	{
		static const TCHAR* const Clips[] = {
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_01.MM_Attack_01"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_02.MM_Attack_02"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_Attack_03.MM_Attack_03"),
			TEXT("/Game/Characters/Mannequins/Anims/Unarmed/Attack/MM_ChargedAttack.MM_ChargedAttack"),
		};
		Which = FMath::Clamp(Which, 0, 3);
		static const EMove PlayerMoves[] = { EMove::LightA, EMove::LightB, EMove::LightC, EMove::LightC };
		static const EMove EnemyMoves[] = { EMove::GhostClaw, EMove::Swipe, EMove::Swipe, EMove::HeavyPunch };
		const bool bPlayer = Character && Character->IsPlayerControlled();
		if (PlayMove(Character, bPlayer ? PlayerMoves[Which] : EnemyMoves[Which], Duration))
		{
			return;
		}
		PlaySequence(Character, Cast<UAnimSequence>(LoadIfPresent(Clips[Which])), Duration, 1, 0.1f, 0.2f);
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

#if !UE_BUILD_SHIPPING
// Ananse.HandProp <mesh part> X Y Z Pitch Yaw Roll: move a carried prop live (all its copies in the world), for tuning
static FAutoConsoleCommandWithWorldAndArgs GAnanseHandPropCommand(TEXT("Ananse.HandProp"),
	TEXT("Ananse.HandProp <mesh part, e.g. Scythe> X Y Z Pitch Yaw Roll: place a carried prop relative to its socket (dev tuning)"),
	FConsoleCommandWithWorldAndArgsDelegate::CreateLambda([](const TArray<FString>& Args, UWorld* World)
	{
		if (Args.Num() < 7)
		{
			for (const AnanseArt::FHandProp& P : AnanseArt::HandProps())
			{
				UE_LOG(LogAnanse, Display, TEXT("HandProp %s on %s: %s %s"), P.Mesh, P.Socket, *P.Offset.ToString(), *P.Rotation.ToString());
			}
			return;
		}
		for (AnanseArt::FHandProp& P : AnanseArt::HandProps())
		{
			if (!FString(P.Mesh).Contains(Args[0])) { continue; }
			P.Offset = FVector(FCString::Atof(*Args[1]), FCString::Atof(*Args[2]), FCString::Atof(*Args[3]));
			P.Rotation = FRotator(FCString::Atof(*Args[4]), FCString::Atof(*Args[5]), FCString::Atof(*Args[6]));
			const FString Name = FPaths::GetCleanFilename(P.Mesh);
			for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
			{
				USkeletalMeshComponent* Body = Cast<USkeletalMeshComponent>(It->GetAttachParent());
				if (It->GetWorld() == World && Body && It->GetStaticMesh() && It->GetStaticMesh()->GetName() == Name)
				{
					AnanseArt::AttachHandProp(Body, P, *It);
				}
			}
			UE_LOG(LogAnanse, Display, TEXT("HandProp %s: %s %s"), P.Mesh, *P.Offset.ToString(), *P.Rotation.ToString());
		}
	}));
#endif
