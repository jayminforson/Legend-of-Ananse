// Legend of Ananse

#pragma once

#include "CoreMinimal.h"
#include "Engine/DataAsset.h"
#include "AnanseCameraSettings.generated.h"

/** Tunable values for Ananse's close over-the-shoulder camera */
USTRUCT(BlueprintType)
struct ANANSE_API FAnanseCameraConfig
{
	GENERATED_BODY()

	/** Distance from the pivot to the camera */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="50", Units="cm"))
	float ArmLength = 260.f;

	/** Offset of the camera at the end of the arm: Y shifts it over Ananse's right shoulder, Z raises it */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	FVector ShoulderOffset = FVector(0.f, 65.f, 55.f);

	/** Height of the arm pivot above the capsule centre */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera")
	FVector PivotOffset = FVector(0.f, 0.f, 20.f);

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera", meta=(ClampMin="30", ClampMax="120", Units="deg"))
	float FieldOfView = 80.f;

	/** Smooth positional follow. Higher = tighter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lag")
	bool bEnablePositionLag = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lag", meta=(ClampMin="0", EditCondition="bEnablePositionLag"))
	float PositionLagSpeed = 12.f;

	/** Caps how far the camera may trail behind, so fast moves never lose Ananse */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lag", meta=(ClampMin="0", Units="cm", EditCondition="bEnablePositionLag"))
	float MaxPositionLagDistance = 60.f;

	/** Smooth rotational follow. Higher = tighter */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lag")
	bool bEnableRotationLag = true;

	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lag", meta=(ClampMin="0", EditCondition="bEnableRotationLag"))
	float RotationLagSpeed = 18.f;

	/** How fast the camera turns to face the locked target */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lock-On", meta=(ClampMin="0"))
	float LockOnRotationSpeed = 8.f;

	/** Extra downward pitch while locked, so both Ananse and the target stay framed */
	UPROPERTY(EditAnywhere, BlueprintReadWrite, Category="Camera|Lock-On", meta=(Units="deg"))
	float LockOnPitchOffset = -8.f;
};

/** Data asset wrapper so camera presets can be authored and swapped without recompiling */
UCLASS(BlueprintType)
class ANANSE_API UAnanseCameraSettings : public UPrimaryDataAsset
{
	GENERATED_BODY()

public:

	UPROPERTY(EditAnywhere, BlueprintReadOnly, Category="Camera", meta=(ShowOnlyInnerProperties))
	FAnanseCameraConfig Config;
};
