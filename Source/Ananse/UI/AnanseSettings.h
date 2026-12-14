// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "GameFramework/SaveGame.h"
#include "InputCoreTypes.h"
#include "AnanseSettings.generated.h"

/** The four difficulty levels of the PRD */
UENUM(BlueprintType)
enum class EAnanseDifficulty : uint8
{
	Story,   // the tale first: enemies barely hurt, gauntlets lose a wave
	Easy,    // gentler blows, gauntlets lose a wave
	Normal,
	Hard     // harder blows, elites join the gauntlets
};

UENUM(BlueprintType)
enum class EAnanseQuality : uint8
{
	Low,
	Medium,
	Custom   // Medium detail at the player's own resolution scale
};

/** Everything the player sets in the Settings screen. Saved between launches (slot "AnanseSettings") */
UCLASS()
class ANANSE_API UAnanseSettingsSave : public USaveGame
{
	GENERATED_BODY()

public:

	UPROPERTY() EAnanseDifficulty Difficulty = EAnanseDifficulty::Normal;
	UPROPERTY() EAnanseQuality Quality = EAnanseQuality::Low;
	/** 50 - 100 (% of the window's pixels drawn, then scaled up) */
	UPROPERTY() int32 ResolutionScale = 100;
	/** Camera turn speed, 0.25 - 2 */
	UPROPERTY() float CameraSensitivity = 1.f;
	UPROPERTY() bool bInvertY = false;
	UPROPERTY() bool bSubtitles = true;
	/** 0 = off, 1 = half, 2 = full */
	UPROPERTY() int32 CameraShake = 2;
	/** Danger markers in shapes and colours that read for every kind of colour vision */
	UPROPERTY() bool bColourBlindMarkers = false;
	/** Hold Square / left click to keep striking instead of pressing again and again */
	UPROPERTY() bool bHoldToRepeat = false;
	UPROPERTY() bool bVSync = true;
	UPROPERTY() bool bNameLabels = true;
	/** Props (pot shards, baskets, stools) simulated by Jolt Physics; off = Unreal's own Chaos physics */
	UPROPERTY() bool bJoltPhysics = true;
	/** The one-time Twist tutorial card has been shown */
	UPROPERTY() bool bSeenTwistTip = false;
	/** Remapped buttons, by control id (missing = default) */
	UPROPERTY() TMap<FName, FKey> PadKeys;
	UPROPERTY() TMap<FName, FKey> KeyboardKeys;
};

/** Ananse Ntontan, the spider's web: the one save of the tale so far (slot "AnanseNtontan") */
UCLASS()
class ANANSE_API UAnanseProgressSave : public USaveGame
{
	GENERATED_BODY()

public:

	/** Map to continue in, e.g. "Lvl_Act1_Tano" (empty = no save yet) */
	UPROPERTY() FString MapName;
	/** Name of the last shrine lit there (empty = the map's start) */
	UPROPERTY() FString ShrineName;
	/** Where it is, for the menu ("The Drowned Palm Grove") */
	UPROPERTY() FString PlaceName;
	UPROPERTY() FDateTime SavedAt;
};

/** One rebindable control */
struct FAnanseControl
{
	FName Id;
	FText Label;
	FKey DefaultPad;
	FKey DefaultKey;
	/** Fixed extra keys (mouse buttons, the old alternates) kept alongside the keyboard key */
	TArray<FKey> Extras;
};

namespace AnanseSettings
{
	ANANSE_API UAnanseSettingsSave& Get();
	ANANSE_API void Save();
	/** Push graphics, VSync and labels to the engine */
	ANANSE_API void ApplyGraphics();

	ANANSE_API const TArray<FAnanseControl>& Controls();
	ANANSE_API FKey PadKey(const FAnanseControl& Control);
	ANANSE_API FKey KeyboardKey(const FAnanseControl& Control);
	/** PlayStation name of a pad key ("Cross", "L2"), else the key's own name */
	ANANSE_API FText KeyName(const FKey& Key);

	/** Damage Ananse takes, scaled for the difficulty */
	ANANSE_API float DamageTakenScale();
	ANANSE_API FText DifficultyName(EAnanseDifficulty Difficulty);

	/** Camera shake strength scale (0, 0.5 or 1) */
	ANANSE_API float CameraShakeScale();

	// --- Ananse Ntontan (progress)
	ANANSE_API UAnanseProgressSave* LoadProgress();
	ANANSE_API void SaveProgress(const FString& MapName, const FString& ShrineName, const FString& PlaceName);
	ANANSE_API void ClearProgress();
}
