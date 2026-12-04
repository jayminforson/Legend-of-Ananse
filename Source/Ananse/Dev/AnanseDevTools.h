// Legend of Ananse

#pragma once

#include "CoreMinimal.h"

class UWorld;

/** Shared helpers for debug commands and scripted tests (non-shipping) */
namespace AnanseDev
{
	/** Put the arena back to its start state: enemies alive at their start spots, pots respawned, player at a start */
	ANANSE_API void ResetArena(UWorld* World);

	/** For scripted tests: ignore real input and freeze ghost AI so only the test drives the game */
	ANANSE_API void PrepareScriptedTest(UWorld* World);
}
