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

	/** Loads /Game/Ananse/Art/Props/<Name> (nullptr if missing) */
	UStaticMesh* LoadProp(const TCHAR* Name);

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
	 * Plays a Manny unarmed attack clip on the character's DefaultSlot, stretched to last Duration seconds.
	 * Which: 0..2 = MM_Attack_01..03, 3 = MM_ChargedAttack. No-op if the clip or anim instance is missing.
	 */
	void PlayAttack(ACharacter* Character, int32 Which, float Duration);

	/** Stops any slot attack clip */
	void StopAttack(ACharacter* Character, float BlendOut = 0.15f);
}
