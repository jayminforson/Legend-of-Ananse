// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "AnanseArt.h"

/**
 * Ananse's staff moves: one row per move, picked by what came just before it.
 *  - Square strings up to four light hits; Triangle (with no Twist to take) ends the string with a heavy that depends
 *    on how many lights came first, or stands alone as the heavy slash.
 *  - In the air (after Cross), Square is an air strike and Triangle slams down.
 *  - Square right after a Slip (Circle) is a kick that breaks Composure.
 * Damage scales the light-hit tuning (UAnanseComposureTuning::MeleeHealth / MeleeComposure).
 */
struct FAnanseComboMove
{
	const TCHAR* Id;          // logged as MOVE <Id>, and what the combo test checks
	const TCHAR* Name;        // for the move sheet
	const TCHAR* Pad;         // PS4 inputs
	AnanseArt::EMove Clip;    // Mixamo clip (Manny's attack clip FallbackClip when it isn't imported)
	int32 FallbackClip;       // 0..2 MM_Attack_01..03, 3 MM_ChargedAttack
	int32 TuningStep;         // which light-hit tuning row it scales (0..2)
	float Duration;           // seconds the clip is fitted to
	float Reach;              // cm in front
	float Radius;             // sweep radius, cm
	float HealthScale;
	float ComposureScale;
	float Knockback;
	float LaunchZ;            // > 0 throws struck enemies up (a launcher)
	bool bHeavy;
	bool bEndsString;         // the next Square starts a new string
};

namespace AnanseCombo
{
	/** Every move, in move-sheet order */
	const TArray<FAnanseComboMove>& All();

	/**
	 * The move for this press. LightsSoFar: lights already in the current string (0..3); bHeavy: Triangle;
	 * bAirborne: falling or jumping; bAfterSlip: within the kick window of a Slip.
	 */
	const FAnanseComboMove& Resolve(int32 LightsSoFar, bool bHeavy, bool bAirborne, bool bAfterSlip);

	/** Seconds after a Slip in which Square kicks */
	constexpr float KickWindow = 0.6f;
}
