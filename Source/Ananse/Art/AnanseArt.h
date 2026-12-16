// Legend of Ananse

#pragma once

#include "CoreMinimal.h"

class ACharacter;
class UMaterialInstanceDynamic;
class UStaticMesh;
class UStaticMeshComponent;

/**
 *  Helpers that put the Blender-made art (Content/Ananse/Art, skinned to SK_Mannequin) on the
 *  gameplay actors. Every helper fails soft: if an art asset is missing from this copy of the
 *  project, the caller keeps its engine-shape placeholder.
 */
namespace AnanseArt
{
	/** Character mesh paths (skinned to SK_Mannequin, feet at the origin) */
	extern const TCHAR* const Ananse;
	extern const TCHAR* const HungryGhost;
	extern const TCHAR* const GraveKeeper;
	extern const TCHAR* const OwuoHerald;
	extern const TCHAR* const OwuoHunter;
	extern const TCHAR* const Ntikuma;
	extern const TCHAR* const Onini;
	extern const TCHAR* const OkonoreYaa;
	extern const TCHAR* const YaNsia;
	extern const TCHAR* const Owuo;

	/** Ananse's body: Ananse.Mesh (console variable / DefaultEngine [ConsoleVariables]) picks the model,
	 *  e.g. the painting-based SKM_Ananse (default) or a MetaHuman export, without code changes */
	ANANSE_API FString AnanseMeshPath();
	extern const TCHAR* const OniniBrood;
	extern const TCHAR* const RiverSpirit;

	/** Loads an asset only if its package exists (no load errors for missing art) */
	UObject* LoadIfPresent(const TCHAR* ObjectPath);

	/**
	 * Flat-colour MID on a placeholder shape: puts M_AnanseFlat (VectorParameter "Color") on the slot first,
	 * because the engine shapes default to the grid material, which ignores "Color".
	 */
	UMaterialInstanceDynamic* FlatMID(class UMeshComponent* Component, int32 Slot = 0);

	/** Loads /Game/Ananse/Art/Props/<Name> (nullptr if missing); Name may have a folder: "GraveKeeper/SM_GraveKeeper_Scythe" */
	UStaticMesh* LoadProp(const TCHAR* Name);

	/**
	 * A prop a character carries. The cast (v2) is modelled empty-handed; gameplay spawns these and attaches them.
	 * The prop meshes (Content/Ananse/Art/Props/<Owner>/SM_<Owner>_<Prop>) have their pivot at the grip and the long
	 * axis on +Z, so Offset and Rotation are small corrections, tunable live with Ananse.HandProp.
	 */
	struct FHandProp
	{
		const TCHAR* Owner;    // the character's art folder: Ananse, GraveKeeper, OwuoHerald...
		const TCHAR* Mesh;     // Owner/SM_Owner_Prop
		const TCHAR* Socket;   // hand_r unless said otherwise; falls back to hand_r if the skeleton lacks it
		FVector Offset;
		FRotator Rotation;
		/** Offset/Rotation are in the mesh's own space at its reference pose rather than the socket's (for skeletons
		 *  without hand bones, like Onini's snake chain: the prop rides the bone but is placed where the hand is modelled) */
		bool bMeshSpace = false;
	};
	/** Every carried prop, for every character */
	ANANSE_API TArray<FHandProp>& HandProps();
	/** The props this character (art folder name) carries */
	ANANSE_API TArray<const FHandProp*> HandPropsOf(const TCHAR* Owner);
	/** Puts Prop on Body (into Reuse if given, else a new component owned by Body's actor); nullptr if the mesh is missing */
	ANANSE_API UStaticMeshComponent* AttachHandProp(class USkeletalMeshComponent* Body, const FHandProp& Prop, UStaticMeshComponent* Reuse = nullptr);
	/** Attaches all of Owner's props to Body, except Skip (a mesh the caller places itself, like Ananse's staff) */
	ANANSE_API TArray<UStaticMeshComponent*> AttachHandProps(class USkeletalMeshComponent* Body, const TCHAR* Owner, const TCHAR* Skip = nullptr);

	/**
	 * Puts the skeletal mesh at MeshPath on Character's mesh component: uniform Scale, feet on the
	 * capsule floor, facing +X, Manny's ABP_Unarmed (if present), eyebrow/eyelash/hair cards made masked.
	 * Returns false (and changes nothing) if the mesh isn't in this copy of the project.
	 */
	bool ApplyCharacterMesh(ACharacter* Character, const TCHAR* MeshPath, float Scale);

	/** Sets the mesh at MeshPath on MeshComp at uniform Scale, with ABP_Unarmed and masked hair cards (no placement) */
	bool ApplySkeletalMesh(class USkeletalMeshComponent* MeshComp, const TCHAR* MeshPath, float Scale);

	/** Adds a fresnel rim overlay in Color to the character's mesh; returns its MID ("Color", "Strength") */
	UMaterialInstanceDynamic* AddRimOverlay(ACharacter* Character, const FLinearColor& Color, float Strength = 3.f);

	/**
	 * Plays an attack on the character's DefaultSlot, stretched to last Duration seconds. With the Mixamo clips imported,
	 * the player's Which 0..2 is the staff string (LightA..C) and an enemy's 0 claw, 1-2 swipe, 3 heavy punch; without
	 * them, Manny's MM_Attack_01..03 / MM_ChargedAttack. No-op if the clip or anim instance is missing.
	 */
	void PlayAttack(ACharacter* Character, int32 Which, float Duration);

	/** Mixamo moves retargeted onto SK_Mannequin (Tools/anim/import_mixamo.py, gitignored /Game/ThirdParty/Mixamo/Manny) */
	enum class EMove : uint8
	{
		LightA, LightB, LightC,                 // Ananse's staff string
		GhostClaw, Swipe, HeavyPunch,           // enemy attacks
		SlipBack, SlipLeft, SlipRight, SlipForward,
		Throw, Catch,
		HitFront, HitHead, HitLeft, HitRight, HitBack,
		Knockdown, GetUp, Stunned,
		ComboEnder, HeavySlash, Spin360, LLHFinisher, Whirlwind, Launcher, AirStrike, AirSlam, Kick,  // the combo table
		Num
	};

	/** The move's clip, or nullptr when the Mixamo clips aren't imported (callers then fall back to Manny's clips) */
	class UAnimSequence* MoveClip(EMove Move);

	/**
	 * Plays a move on the character's DefaultSlot. Duration > 0 fits it like PlayAttack; <= 0 plays it at its own speed.
	 * Loops > 1 repeats it (0 = until stopped). Returns false (and plays nothing) if the clip is missing or the mesh isn't
	 * on SK_Mannequin.
	 */
	bool PlayMove(ACharacter* Character, EMove Move, float Duration = 0.f, int32 Loops = 1, float BlendIn = 0.1f, float BlendOut = 0.2f);

	/** A hit reaction from the direction of From: front, head (heavy), left, right or back */
	bool PlayHitReaction(ACharacter* Character, const FVector& From, bool bHeavy);

	/** Stops any slot attack clip */
	void StopAttack(ACharacter* Character, float BlendOut = 0.15f);
}
